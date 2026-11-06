#include "platform/win/CpuProvider.h"

#include <windows.h>

#include <cmath>

#include <vector>

#include <QSettings>

#include "core/model/SystemSnapshot.h"
#include "platform/win/PdhQuery.h"

namespace pulse::platform {
namespace {

constexpr const wchar_t *kUtilityCounter =
    L"\\Processor Information(_Total)\\% Processor Utility";
constexpr const wchar_t *kPerformanceCounter =
    L"\\Processor Information(_Total)\\% Processor Performance";
constexpr const wchar_t *kTimeCounter = L"\\Processor(_Total)\\% Processor Time";
/// ACPI 热区（thermal zone）温度，单位 0.1 K。语义上不是 CPU 核心温度。
constexpr const wchar_t *kThermalZoneCounter =
    L"\\Thermal Zone Information(\\_TZ.TZ0)\\High Precision Temperature";
constexpr double kKelvinOffset = 273.15;
constexpr double kMinCelsius = -40.0;
constexpr double kMaxCelsius = 150.0;

double clampPercent(double value)
{
    if (value < 0.0) {
        return 0.0;
    }
    if (value > 100.0) {
        return 100.0;
    }
    return value;
}

struct StaticInfo {
    QString modelName;
    quint32 physicalCores = 0;
    quint32 logicalCores = 0;
    double baseMhz = 0.0;
};

StaticInfo readStaticInfo()
{
    StaticInfo info;

    QSettings cpuKey(
        QStringLiteral("HKEY_LOCAL_MACHINE\\HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0"),
        QSettings::NativeFormat);
    info.modelName = cpuKey.value(QStringLiteral("ProcessorNameString")).toString().trimmed();
    const double baseMhz = cpuKey.value(QStringLiteral("~MHz")).toDouble();
    if (baseMhz > 0.0) {
        info.baseMhz = baseMhz;
    }

    info.logicalCores = static_cast<quint32>(::GetActiveProcessorCount(ALL_PROCESSOR_GROUPS));

    DWORD length = 0;
    ::GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &length);
    if (length > 0) {
        std::vector<unsigned char> buffer(length);
        if (::GetLogicalProcessorInformationEx(
                RelationProcessorCore,
                reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buffer.data()),
                &length)
            != FALSE) {
            quint32 cores = 0;
            DWORD offset = 0;
            while (offset < length) {
                const auto *entry = reinterpret_cast<const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *>(
                    buffer.data() + offset);
                if (entry->Size == 0) {
                    break;
                }
                if (entry->Relationship == RelationProcessorCore) {
                    ++cores;
                }
                offset += entry->Size;
            }
            info.physicalCores = cores;
        }
    }

    return info;
}

} // namespace

struct CpuProvider::Impl {
    detail::PdhQuery query;
    PDH_HCOUNTER usage = nullptr;
    PDH_HCOUNTER performance = nullptr;
    PDH_HCOUNTER thermalZone = nullptr;
    std::vector<PDH_HCOUNTER> perCore;
    StaticInfo info;
    QString usageLabel;
    bool ready = false;
};

CpuProvider::CpuProvider()
    : m_impl(std::make_unique<Impl>())
{
}

CpuProvider::~CpuProvider() = default;

QString CpuProvider::name() const
{
    return QStringLiteral("pdh");
}

bool CpuProvider::initialize(QString *error)
{
    m_impl->info = readStaticInfo();

    if (!m_impl->query.open(error)) {
        return false;
    }

    QString localError;
    if (m_impl->query.addCounter(QString::fromWCharArray(kUtilityCounter), &m_impl->usage, &localError)) {
        m_impl->usageLabel = QStringLiteral("Processor Information(_Total)\\% Processor Utility");
        if (!m_impl->query.addCounter(QString::fromWCharArray(kPerformanceCounter),
                                      &m_impl->performance, &localError)) {
            m_impl->performance = nullptr;
        }
    } else if (m_impl->query.addCounter(QString::fromWCharArray(kTimeCounter), &m_impl->usage,
                                        &localError)) {
        m_impl->usageLabel = QStringLiteral("Processor(_Total)\\% Processor Time");
    } else {
        if (error != nullptr) {
            *error = localError;
        }
        return false;
    }

    // ACPI 热区温度（可选）：计数器不存在则保持 nullptr，采样时返回 N/A。
    if (m_impl->query.addCounter(QString::fromWCharArray(kThermalZoneCounter),
                                 &m_impl->thermalZone, nullptr)) {
        // 计数器存在，值在 sample() 中读取并校验
    } else {
        m_impl->thermalZone = nullptr;
    }

    // 每核计数器：任一组失败就整体放弃，避免 UI 出现半残缺数据。
    for (quint32 i = 0; i < m_impl->info.logicalCores; ++i) {
        PDH_HCOUNTER counter = nullptr;
        const QString path =
            QStringLiteral("\\Processor Information(0,%1)\\% Processor Utility").arg(i);
        if (!m_impl->query.addCounter(path, &counter, nullptr)) {
            m_impl->perCore.clear();
            break;
        }
        m_impl->perCore.push_back(counter);
    }

    // PDH 比率型计数器第一次采集只是建立基线，丢弃。
    if (!m_impl->query.collect(error)) {
        return false;
    }

    m_impl->ready = true;
    return true;
}

void CpuProvider::sample(core::CpuInfo &out)
{
    out.modelName = m_impl->info.modelName;
    out.physicalCores = m_impl->info.physicalCores;
    out.logicalCores = m_impl->info.logicalCores;
    out.packagePowerW = core::Metric<double>::unavailable(QStringLiteral("not collected in phase 2"));
    out.perCoreUsagePercent.clear();

    if (!m_impl->ready) {
        out.usagePercent = core::Metric<double>::unavailable(QStringLiteral("provider not initialized"));
        out.currentClockMHz = core::Metric<double>::unavailable(QStringLiteral("provider not initialized"));
        out.temperatureC = core::Metric<double>::unavailable(QStringLiteral("provider not initialized"));
        return;
    }

    QString error;
    if (!m_impl->query.collect(&error)) {
        out.usagePercent = core::Metric<double>::unavailable(error);
        out.currentClockMHz = core::Metric<double>::unavailable(error);
        out.temperatureC = core::Metric<double>::unavailable(error);
        return;
    }

    double usage = 0.0;
    if (m_impl->query.doubleValue(m_impl->usage, &usage, &error)) {
        auto metric = core::Metric<double>::available(clampPercent(usage));
        metric.detail = m_impl->usageLabel;
        out.usagePercent = metric;
    } else {
        out.usagePercent = core::Metric<double>::unavailable(error);
    }

    out.temperatureC = readThermalZone();

    if (m_impl->performance != nullptr) {
        double performance = 0.0;
        if (m_impl->query.doubleValue(m_impl->performance, &performance, &error)
            && m_impl->info.baseMhz > 0.0) {
            out.currentClockMHz =
                core::Metric<double>::available(m_impl->info.baseMhz * performance / 100.0);
        } else {
            out.currentClockMHz = core::Metric<double>::unavailable(error);
        }
    } else {
        out.currentClockMHz =
            core::Metric<double>::unavailable(QStringLiteral("frequency counter unavailable"));
    }

    out.perCoreUsagePercent.reserve(m_impl->perCore.size());
    for (PDH_HCOUNTER counter : m_impl->perCore) {
        double value = 0.0;
        if (m_impl->query.doubleValue(counter, &value, nullptr)) {
            out.perCoreUsagePercent.push_back(core::Metric<double>::available(clampPercent(value)));
        } else {
            out.perCoreUsagePercent.push_back(core::Metric<double>::unavailable());
        }
    }
}

core::Metric<double> CpuProvider::readThermalZone() const
{
    if (m_impl->thermalZone == nullptr) {
        return core::Metric<double>::unavailable(
            QStringLiteral("ACPI thermal zone counter not present on this machine"));
    }

    double raw = 0.0;
    QString error;
    if (!m_impl->query.doubleValue(m_impl->thermalZone, &raw, &error)) {
        return core::Metric<double>::unavailable(error);
    }

    const double celsius = raw / 10.0 - kKelvinOffset;
    if (!std::isfinite(celsius) || celsius < kMinCelsius || celsius > kMaxCelsius) {
        return core::Metric<double>::unavailable(
            QStringLiteral("ACPI thermal zone reading out of range: %1").arg(celsius, 0, 'f', 1));
    }

    auto metric = core::Metric<double>::available(celsius);
    metric.detail = QStringLiteral("ACPI thermal zone \\_TZ.TZ0");
    return metric;
}

} // namespace pulse::platform