#include "platform/win/PowerProvider.h"

#include <windows.h>
#include <batclass.h>
#include <setupapi.h>
#include <winioctl.h>

#include <vector>

#include <QDateTime>
#include <QStringList>

#include "platform/win/BatteryParsing.h"

namespace pulse::platform {
namespace {

// 电池设备接口 GUID
const GUID kGUID_DEVINTERFACE_BATTERY =
    {0x72631e54, 0x78A4, 0x11d0, {0xbc, 0xf7, 0x00, 0xaa, 0x00, 0xb7, 0xb3, 0x2a}};

constexpr qint64 kInfoIntervalMs = 30000;   // 容量/健康 30 s
constexpr DWORD kNoBatteryFlag = 128;

struct BatterySlot {
    QString path;
    HANDLE handle = INVALID_HANDLE_VALUE;
    ULONG tag = 0;

    bool hasInfo = false;
    quint64 designedMWh = 0;
    quint64 fullChargedMWh = 0;
    quint64 cycleCount = 0;
    quint32 capabilities = 0;
    qint64 infoSampledAtMs = 0;   // 最后一次成功
    qint64 infoAttemptedAtMs = 0; // 最后一次尝试（含失败）
    int lastInfoError = 0;

    long capacityMWh = 0;
    long voltageMv = 0;
    long rateMw = 0;
    bool statusValid = false;
    quint32 powerState = 0;
};

} // namespace

struct PowerProvider::Impl {
    std::vector<BatterySlot> batteries;
    bool enumerated = false;
};

PowerProvider::PowerProvider()
    : m_impl(std::make_unique<Impl>())
{
}

PowerProvider::~PowerProvider()
{
    for (auto &slot : m_impl->batteries) {
        if (slot.handle != INVALID_HANDLE_VALUE) {
            ::CloseHandle(slot.handle);
        }
    }
}

QString PowerProvider::name() const
{
    return QStringLiteral("battery-ioctl");
}

bool PowerProvider::initialize(QString *)
{
    // D3：重复初始化时先释放旧句柄，避免泄漏
    for (auto &slot : m_impl->batteries) {
        if (slot.handle != INVALID_HANDLE_VALUE) {
            ::CloseHandle(slot.handle);
            slot.handle = INVALID_HANDLE_VALUE;
        }
    }
    m_impl->batteries.clear();

    HDEVINFO deviceInfo = ::SetupDiGetClassDevsW(&kGUID_DEVINTERFACE_BATTERY, nullptr, nullptr,
                                                 DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (deviceInfo == INVALID_HANDLE_VALUE) {
        return true;   // 无电池设备也算初始化成功（台式机）
    }

    SP_DEVICE_INTERFACE_DATA interfaceData{};
    interfaceData.cbSize = sizeof(interfaceData);

    for (DWORD index = 0;
         ::SetupDiEnumDeviceInterfaces(deviceInfo, nullptr, &kGUID_DEVINTERFACE_BATTERY, index,
                                       &interfaceData) != FALSE;
         ++index) {
        DWORD requiredSize = 0;
        ::SetupDiGetDeviceInterfaceDetailW(deviceInfo, &interfaceData, nullptr, 0, &requiredSize, nullptr);
        if (requiredSize == 0) {
            continue;
        }

        std::vector<unsigned char> buffer(requiredSize);
        auto *detail = reinterpret_cast<PSP_DEVICE_INTERFACE_DETAIL_DATA_W>(buffer.data());
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
        if (::SetupDiGetDeviceInterfaceDetailW(deviceInfo, &interfaceData, detail, requiredSize,
                                               nullptr, nullptr)
            == FALSE) {
            continue;
        }

        BatterySlot slot;
        slot.path = QString::fromWCharArray(detail->DevicePath);
        slot.handle = ::CreateFileW(detail->DevicePath, GENERIC_READ | GENERIC_WRITE,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        m_impl->batteries.push_back(std::move(slot));   // 打不开也保留占位，便于统计设备数
    }

    ::SetupDiDestroyDeviceInfoList(deviceInfo);
    m_impl->enumerated = true;
    return true;
}

void PowerProvider::sample(core::PowerInfo &out)
{
    SYSTEM_POWER_STATUS system{};
    const bool systemOk = ::GetSystemPowerStatus(&system) != FALSE;
    const bool noBattery = systemOk && (system.BatteryFlag == kNoBatteryFlag);

    const qint64 now = QDateTime::currentMSecsSinceEpoch();

    quint64 designedSum = 0;
    quint64 fullSum = 0;
    quint64 cycleSum = 0;
    double capacitySum = 0.0;
    double voltageSum = 0.0;
    int voltageCount = 0;
    double powerSum = 0.0;
    int powerCount = 0;
    bool anyStatus = false;
    bool anyUnknownRate = false;
    quint32 powerStateOr = 0;
    bool infoComplete = true;
    bool anyInfo = false;
    qint64 oldestInfoMs = 0;
    qint64 oldestAttemptMs = 0;
    int infoError = 0;
    bool anyInfoAttempted = false;

    for (auto &slot : m_impl->batteries) {
        if (slot.handle == INVALID_HANDLE_VALUE) {
            continue;
        }

        // --- BatteryTag：失效时重取一次 ---
        auto ensureTag = [&slot]() -> bool {
            ULONG wait = 0;
            ULONG tag = 0;
            DWORD returned = 0;
            if (::DeviceIoControl(slot.handle, IOCTL_BATTERY_QUERY_TAG, &wait, sizeof(wait),
                                  &tag, sizeof(tag), &returned, nullptr)
                == FALSE) {
                return false;
            }
            slot.tag = tag;
            return tag != 0;
        };

        if (slot.tag == 0 && !ensureTag()) {
            infoComplete = false;
            continue;
        }

        // --- 容量 / 健康（30 s 节流）---
        BatteryInfoState infoState;
        infoState.hasValue = slot.hasInfo;
        infoState.designedMWh = slot.designedMWh;
        infoState.fullChargedMWh = slot.fullChargedMWh;
        infoState.cycleCount = slot.cycleCount;
        infoState.lastAttemptMs = slot.infoAttemptedAtMs;
        infoState.lastSuccessMs = slot.infoSampledAtMs;
        infoState.lastError = slot.lastInfoError;

        const bool infoDue = isInfoQueryDue(infoState, now, kInfoIntervalMs);
        if (infoDue) {
            anyInfoAttempted = true;
            slot.infoAttemptedAtMs = now;   // 每次实际尝试都记录（失败同样计入）
        }
        if (infoDue) {
            BATTERY_QUERY_INFORMATION query{};
            query.BatteryTag = slot.tag;
            query.InformationLevel = BatteryInformation;

            BATTERY_INFORMATION info{};
            DWORD returned = 0;
            BOOL ok = ::DeviceIoControl(slot.handle, IOCTL_BATTERY_QUERY_INFORMATION, &query,
                                        sizeof(query), &info, sizeof(info), &returned, nullptr);
            if (!ok) {
                const DWORD error = ::GetLastError();
                if (error == ERROR_FILE_NOT_FOUND || error == ERROR_INVALID_PARAMETER) {
                    // Tag 失效：重取一次再试（不无限重试）
                    slot.tag = 0;
                    if (ensureTag()) {
                        query.BatteryTag = slot.tag;
                        ok = ::DeviceIoControl(slot.handle, IOCTL_BATTERY_QUERY_INFORMATION, &query,
                                               sizeof(query), &info, sizeof(info), &returned, nullptr);
                    }
                }
            }

            if (ok) {
                slot.capabilities = info.Capabilities;
                slot.designedMWh = info.DesignedCapacity;
                slot.fullChargedMWh = info.FullChargedCapacity;
                slot.cycleCount = info.CycleCount;
                slot.hasInfo = true;
                slot.infoSampledAtMs = now;
                slot.lastInfoError = 0;
            } else {
                slot.lastInfoError = static_cast<int>(::GetLastError());
                if (slot.lastInfoError == 0) {
                    slot.lastInfoError = ERROR_GEN_FAILURE;
                }
            }
        }

        if (slot.hasInfo) {
            anyInfo = true;
            designedSum += slot.designedMWh;
            fullSum += slot.fullChargedMWh;
            cycleSum += slot.cycleCount;
            if (oldestInfoMs == 0 || slot.infoSampledAtMs < oldestInfoMs) {
                oldestInfoMs = slot.infoSampledAtMs;
            }
        } else {
            infoComplete = false;
        }
        if (slot.infoAttemptedAtMs != 0
            && (oldestAttemptMs == 0 || slot.infoAttemptedAtMs < oldestAttemptMs)) {
            oldestAttemptMs = slot.infoAttemptedAtMs;
        }
        if (slot.lastInfoError != 0) {
            infoError = slot.lastInfoError;
        }

        // --- 实时状态（每帧）---
        BATTERY_WAIT_STATUS waitStatus{};
        waitStatus.BatteryTag = slot.tag;
        BATTERY_STATUS status{};
        DWORD statusReturned = 0;
        BOOL statusOk = ::DeviceIoControl(slot.handle, IOCTL_BATTERY_QUERY_STATUS, &waitStatus,
                                          sizeof(waitStatus), &status, sizeof(status),
                                          &statusReturned, nullptr);
        if (!statusOk) {
            const DWORD error = ::GetLastError();
            if (error == ERROR_FILE_NOT_FOUND || error == ERROR_INVALID_PARAMETER) {
                slot.tag = 0;
                if (ensureTag()) {
                    waitStatus.BatteryTag = slot.tag;
                    statusOk = ::DeviceIoControl(slot.handle, IOCTL_BATTERY_QUERY_STATUS, &waitStatus,
                                                 sizeof(waitStatus), &status, sizeof(status),
                                                 &statusReturned, nullptr);
                }
            }
        }

        if (statusOk) {
            slot.statusValid = true;
            slot.powerState = status.PowerState;
            slot.capacityMWh = status.Capacity;
            slot.voltageMv = status.Voltage;
            slot.rateMw = status.Rate;

            anyStatus = true;
            powerStateOr |= status.PowerState;
            capacitySum += static_cast<double>(status.Capacity);
            if (status.Voltage > 0) {
                voltageSum += static_cast<double>(status.Voltage);
                ++voltageCount;
            }
            if (isUnknownRate(status.Rate)) {
                anyUnknownRate = true;
            } else {
                powerSum += normalizeRateMw(status.Rate);
                ++powerCount;
            }
        }
    }

    // ---- 汇总到 PowerInfo ----
    out.batteryCount = static_cast<int>(m_impl->batteries.size());
    out.isBatteryPresent = !m_impl->batteries.empty() && !noBattery;

    const bool acFromSystem = systemOk && system.ACLineStatus == 1;
    out.isOnAcPower = anyStatus ? isOnAcPower(powerStateOr) : acFromSystem;

    if (anyStatus) {
        out.chargeState = chargeStateFromPowerState(powerStateOr);
    } else if (systemOk && acFromSystem) {
        out.chargeState = core::ChargeState::NotCharging;
    } else {
        out.chargeState = core::ChargeState::Unknown;
    }

    if (systemOk && system.BatteryLifePercent != 255 && !noBattery) {
        out.batteryPercent = core::Metric<double>::available(system.BatteryLifePercent);
    } else {
        out.batteryPercent = core::Metric<double>::unavailable(
            noBattery ? QStringLiteral("no battery present") : QStringLiteral("charge percent unavailable"));
    }

    // 剩余时间：AC 供电时属于"不适用"，用 detail 区分，UI 显示 "—"
    if (out.isOnAcPower) {
        out.secondsRemaining = core::Metric<qint64>::unavailable(QStringLiteral("on AC power"));
    } else if (systemOk && system.BatteryLifeTime != static_cast<DWORD>(-1)) {
        out.secondsRemaining = core::Metric<qint64>::available(system.BatteryLifeTime);
    } else {
        out.secondsRemaining = core::Metric<qint64>::unavailable(QStringLiteral("remaining time unknown"));
    }

    // 功率：归一化后求和；全部未知 → N/A（不当 0）
    if (powerCount > 0) {
        out.batteryPowerW = core::Metric<double>::available(powerSum / 1000.0);
        out.batteryPowerW.detail = QStringLiteral("BatteryIOCTL, normalized (discharge positive)");
    } else {
        out.batteryPowerW = core::Metric<double>::unavailable(
            anyUnknownRate ? QStringLiteral("BATTERY_UNKNOWN_RATE") : QStringLiteral("no battery status"));
    }

    if (anyStatus && !anyUnknownRate) {
        out.rawRateMW = core::Metric<double>::available(static_cast<double>(-powerSum));
    } else {
        out.rawRateMW = core::Metric<double>::unavailable(QStringLiteral("raw rate unavailable"));
    }

    // 容量 / 健康：多电池加权（ΣFull / ΣDesigned），不完整则明确 N/A
    if (anyInfo && infoComplete) {
        out.designedCapacityMWh = core::Metric<quint64>::available(designedSum);
        out.fullChargedCapacityMWh = core::Metric<quint64>::available(fullSum);
        out.cycleCount = core::Metric<quint64>::available(cycleSum);
        out.designedCapacityMWh.detail = QStringLiteral("BatteryIOCTL");
        out.fullChargedCapacityMWh.detail = QStringLiteral("BatteryIOCTL");

        const auto health = healthPercent(designedSum, fullSum);
        if (health.has_value()) {
            auto metric = core::Metric<double>::available(*health);
            metric.detail = QStringLiteral("BatteryIOCTL: %1 / %2 mWh")
                                .arg(fullSum)
                                .arg(designedSum);
            out.batteryHealthPercent = metric;
        } else {
            out.batteryHealthPercent =
                core::Metric<double>::unavailable(QStringLiteral("capacity data invalid"));
        }
    } else {
        const QString why = anyInfo ? QStringLiteral("incomplete battery data")
                                    : QStringLiteral("BatteryIOCTL unavailable");
        out.designedCapacityMWh = core::Metric<quint64>::unavailable(why);
        out.fullChargedCapacityMWh = core::Metric<quint64>::unavailable(why);
        out.cycleCount = core::Metric<quint64>::unavailable(why);
        out.batteryHealthPercent = core::Metric<double>::unavailable(why);
    }

    // 节流 / 失败 / 过期：由纯函数状态机推导，失败不再伪装成节流
    BatteryInfoState aggregated;
    aggregated.hasValue = anyInfo && infoComplete;
    aggregated.designedMWh = designedSum;
    aggregated.fullChargedMWh = fullSum;
    aggregated.cycleCount = cycleSum;
    aggregated.lastSuccessMs = oldestInfoMs;
    aggregated.lastAttemptMs = oldestAttemptMs;
    aggregated.lastError = infoError;

    const auto outcome = infoOutcome(aggregated, now, kInfoIntervalMs, anyInfoAttempted);
    if (out.batteryHealthPercent.value.has_value()) {
        out.batteryHealthPercent.status = outcome.status;
        out.batteryHealthPercent.detail = QStringLiteral("%1 | %2 / %3 mWh")
                                              .arg(outcome.detail)
                                              .arg(fullSum)
                                              .arg(designedSum);
    }

    // D1：容量与电压只依赖"是否存在有效电池状态"，与功率是否有效无关
    if (anyStatus) {
        out.currentCapacityMWh = core::Metric<double>::available(capacitySum);
        if (voltageCount > 0) {
            out.voltageV = core::Metric<double>::available(voltageSum / voltageCount / 1000.0);
        } else {
            out.voltageV = core::Metric<double>::unavailable(QStringLiteral("no voltage"));
        }
    } else {
        out.currentCapacityMWh = core::Metric<double>::unavailable(QStringLiteral("no battery status"));
        out.voltageV = core::Metric<double>::unavailable(QStringLiteral("no battery status"));
    }
}

} // namespace pulse::platform