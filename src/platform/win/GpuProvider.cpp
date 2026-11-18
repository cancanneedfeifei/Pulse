#include "platform/win/GpuProvider.h"

#include <utility>

#include <QSet>
#include <QStringList>

#include "core/model/SystemSnapshot.h"
#include "platform/win/GpuEngineAggregator.h"
#include "platform/win/GpuEnumerator.h"
#include "platform/win/GpuPdhSource.h"

namespace pulse::platform {
namespace {

core::Metric<double> usageMetric(const std::optional<double> &usage, const QString &why)
{
    if (!usage.has_value()) {
        return core::Metric<double>::unavailable(why);
    }
    auto metric = core::Metric<double>::available(*usage);
    metric.detail = QStringLiteral("PDH GPU ENGINE AGGREGATE");
    return metric;
}

} // namespace

struct GpuProvider::Impl {
    std::vector<std::shared_ptr<core::IGpuSensorBackend>> backends;
    std::vector<GpuAdapterInfo> adapters;
    std::vector<int> ordinals;
    GpuPdhSource pdh;
    QString backendError;
    QString pdhError;
    bool ready = false;
};

GpuProvider::GpuProvider(std::shared_ptr<core::IGpuSensorBackend> vendorBackend)
    : m_impl(std::make_unique<Impl>())
{
    if (vendorBackend != nullptr) {
        m_impl->backends.push_back(std::move(vendorBackend));
    }
}

GpuProvider::GpuProvider(std::vector<std::unique_ptr<core::IGpuSensorBackend>> vendorBackends)
    : m_impl(std::make_unique<Impl>())
{
    for (auto &backend : vendorBackends) {
        m_impl->backends.push_back(std::move(backend));   // unique_ptr → shared_ptr
    }
}

GpuProvider::~GpuProvider() = default;

QString GpuProvider::name() const
{
    return QStringLiteral("dxgi+pdh");
}

bool GpuProvider::initialize(QString *error)
{
    m_impl->adapters = enumerateGpuAdapters();
    // P3：为适配器补 PCI 位置（唯一命中才赋值，同型号多卡保持未知）
    assignPciIdentities(m_impl->adapters, enumerateDisplayPciIdentities());
    m_impl->ordinals = vendorOrdinals(m_impl->adapters);
    if (m_impl->adapters.empty()) {
        if (error != nullptr) {
            *error = QStringLiteral("no hardware GPU adapter found");
        }
        return false;
    }

    if (!m_impl->pdh.initialize(m_impl->adapters, &m_impl->pdhError)) {
        m_impl->pdhError = QStringLiteral("PDH GPU counters unavailable");
    }

    // 厂商后端逐个独立初始化；任何一个失败只剔除自己，通用能力照常工作
    QStringList failures;
    for (auto it = m_impl->backends.begin(); it != m_impl->backends.end();) {
        QString backendError;
        if ((*it)->initialize(&backendError)) {
            ++it;
        } else {
            failures.append(QStringLiteral("%1: %2").arg((*it)->name(), backendError));
            it = m_impl->backends.erase(it);
        }
    }
    m_impl->backendError = failures.join(QStringLiteral("; "));

    m_impl->ready = true;
    return true;
}

void GpuProvider::sample(std::vector<core::GpuInfo> &out)
{
    out.clear();
    if (!m_impl->ready) {
        return;
    }

    std::vector<GpuEngineSample> engines;
    QString sampleError;
    const bool pdhOk = m_impl->pdh.sample(&engines, &sampleError);

    QSet<QString> usedSignatures;   // 防止同名多卡被同一后端重复供给

    for (size_t index = 0; index < m_impl->adapters.size(); ++index) {
        const auto &adapter = m_impl->adapters.at(index);

        core::GpuInfo info;
        info.name = adapter.name;
        info.vendor = gpuVendorName(adapter.vendorId);
        info.vendorId = static_cast<quint16>(adapter.vendorId);
        info.deviceId = adapter.deviceId;
        info.type = gpuTypeForAdapter(adapter.vendorId, adapter.name);
        info.isPrimary = false;   // 主卡在循环结束后统一判定

        const auto usage = pdhOk ? aggregateGpuUsage(engines, adapter.luidLow, adapter.luidHigh)
                                 : std::nullopt;
        info.usagePercent = usageMetric(usage, pdhOk
                                                   ? QStringLiteral("PDH GPU Engine has no samples for this adapter")
                                                   : sampleError);

        if (adapter.dedicatedVideoMemory > 0) {
            info.vramTotalBytes = core::Metric<quint64>::available(adapter.dedicatedVideoMemory);
        } else {
            info.vramTotalBytes = core::Metric<quint64>::unavailable(QStringLiteral("DXGI reported 0 dedicated memory"));
        }

        if (adapter.sharedSystemMemory > 0) {
            info.sharedMemoryLimitBytes = core::Metric<quint64>::available(adapter.sharedSystemMemory);
            info.sharedMemoryLimitBytes.detail = QStringLiteral("DXGI SharedSystemMemory (upper bound)");
        } else {
            info.sharedMemoryLimitBytes =
                core::Metric<quint64>::unavailable(QStringLiteral("DXGI reported 0 shared memory"));
        }
        info.sharedMemoryUsedBytes =
            core::Metric<quint64>::unavailable(QStringLiteral("device-level shared usage is not exposed"));

        const auto dedicated = m_impl->pdh.dedicatedUsage(adapter.luidLow, adapter.luidHigh);
        if (dedicated.has_value()) {
            auto metric = core::Metric<quint64>::available(*dedicated);
            metric.detail = QStringLiteral("PDH GPU Adapter Memory (dedicated)");
            info.vramUsedBytes = metric;
        } else {
            info.vramUsedBytes = core::Metric<quint64>::unavailable(QStringLiteral("PDH GPU Adapter Memory unavailable"));
        }

        // 厂商传感器：按 VendorId 选择后端；未注册对应厂商则保持 N/A
        core::GpuDeviceKey key;
        key.name = adapter.name;
        key.vendorId = static_cast<quint16>(adapter.vendorId);
        key.deviceId = adapter.deviceId;
        key.luidLow = adapter.luidLow;
        key.luidHigh = adapter.luidHigh;
        key.vendorOrdinal = index < m_impl->ordinals.size()
                                ? m_impl->ordinals.at(index)
                                : 0;
        key.hasPciIdentity = adapter.hasPciIdentity;
        key.pciBus = adapter.pciBus;
        key.pciDevice = adapter.pciDevice;
        key.pciFunction = adapter.pciFunction;

        core::GpuSensorReading reading;
        bool hasVendor = false;
        for (const auto &backend : m_impl->backends) {
            const quint32 backendVendor = backend->vendorId();
            if (backendVendor != 0 && backendVendor != adapter.vendorId) {
                continue;
            }
            // 同名同厂商多卡：同一后端只服务一次，避免把 device 0 的数据复制给第二块卡
            const QString signature =
                backend->name()
                + (adapter.hasPciIdentity
                       ? QStringLiteral("|pci:%1:%2:%3")
                             .arg(adapter.pciBus)
                             .arg(adapter.pciDevice)
                             .arg(adapter.pciFunction)
                       : QStringLiteral("|name:") + adapter.name.toLower());
            if (usedSignatures.contains(signature)) {
                break;
            }
            if (backend->readSensors(key, &reading)) {
                hasVendor = true;
                usedSignatures.insert(signature);
            }
            break;   // 同一厂商按注册顺序取第一个匹配后端
        }
        if (hasVendor) {
            // F2：显存以 NVML 为准（厂商口径），覆盖 DXGI/PDH 的通用值
            if (reading.memoryTotalBytes.has_value()) {
                info.vramTotalBytes = core::Metric<quint64>::available(*reading.memoryTotalBytes);
                info.vramTotalBytes.detail = reading.detail;
            }
            if (reading.memoryUsedBytes.has_value()) {
                info.vramUsedBytes = core::Metric<quint64>::available(*reading.memoryUsedBytes);
                info.vramUsedBytes.detail = reading.detail;
            }
            if (reading.memoryFreeBytes.has_value()) {
                info.vramFreeBytes = core::Metric<quint64>::available(*reading.memoryFreeBytes);
                info.vramFreeBytes.detail = reading.detail;
            }

            auto toMetric = [&reading](const std::optional<double> &value) {
                if (!value.has_value()) {
                    return core::Metric<double>::unavailable(QStringLiteral("not supported by NVML"));
                }
                auto metric = core::Metric<double>::available(*value);
                metric.detail = reading.detail;
                return metric;
            };
            info.temperatureC = toMetric(reading.temperatureC);
            info.powerW = toMetric(reading.powerW);
            info.fanPercent = toMetric(reading.fanPercent);
            info.coreClockMHz = toMetric(reading.coreClockMHz);
            info.memoryClockMHz = toMetric(reading.memoryClockMHz);
        } else {
            const QString why = adapter.vendorId == 0x10DE
                                    ? QStringLiteral("vendor backend unavailable")
                                    : QStringLiteral("vendor sensors not implemented for this vendor");
            info.temperatureC = core::Metric<double>::unavailable(why);
            info.powerW = core::Metric<double>::unavailable(why);
            info.fanPercent = core::Metric<double>::unavailable(why);
            info.coreClockMHz = core::Metric<double>::unavailable(why);
            info.memoryClockMHz = core::Metric<double>::unavailable(why);
        }

        // 专用显存使用率：两个值都来自设备级统计
        if (info.vramTotalBytes.value.has_value() && info.vramUsedBytes.value.has_value()
            && *info.vramTotalBytes.value > 0) {
            const double used = static_cast<double>(*info.vramUsedBytes.value);
            const double total = static_cast<double>(*info.vramTotalBytes.value);
            info.memoryUsagePercent = core::Metric<double>::available(used / total * 100.0);
            info.memoryUsagePercent.detail = QStringLiteral("dedicated used / dedicated total");
        } else {
            info.memoryUsagePercent =
                core::Metric<double>::unavailable(QStringLiteral("dedicated memory not fully available"));
        }

        // 剩余显存兜底：只在总量/已用都有、且剩余缺失时推导
        if (!info.vramFreeBytes.value.has_value() && info.vramTotalBytes.value.has_value()
            && info.vramUsedBytes.value.has_value()
            && *info.vramTotalBytes.value >= *info.vramUsedBytes.value) {
            info.vramFreeBytes = core::Metric<quint64>::available(
                *info.vramTotalBytes.value - *info.vramUsedBytes.value);
            info.vramFreeBytes.detail = QStringLiteral("total - used (derived)");
        }

        // F2：显存温度（NVML field 82 = NVML_FI_DEV_MEMORY_TEMP）
        // 只接受 (0, 150] °C 的有效值；失败保留具体原因，且不影响其它指标
        if (reading.memoryTemperatureC.has_value()) {
            const double celsius = *reading.memoryTemperatureC;
            if (celsius > 0.0 && celsius <= 150.0) {
                info.memoryTemperatureC = core::Metric<double>::available(celsius);
                info.memoryTemperatureC.detail = QStringLiteral("NVML memory temperature (field 82)");
            } else {
                info.memoryTemperatureC =
                    core::Metric<double>::unavailable(QStringLiteral("invalid memory temperature value"));
            }
        } else {
            info.memoryTemperatureC = core::Metric<double>::unavailable(
                reading.memoryTemperatureDetail.isEmpty()
                    ? QStringLiteral("memory temperature not reported by device")
                    : reading.memoryTemperatureDetail);
        }

        // P1：由既有结果推导状态；不改变任何采集行为
        const auto stateOf = [hasVendor](const core::Metric<double> &metric) {
            core::GpuSensorState state;
            state.detail = metric.detail;
            if (metric.value.has_value()) {
                state.status = core::SensorStatus::Supported;
            } else if (hasVendor) {
                state.status = core::SensorStatus::Unsupported;
            } else {
                state.status = core::SensorStatus::Unavailable;
            }
            return state;
        };

        info.usageStatus.status = info.usagePercent.value.has_value()
                                      ? core::SensorStatus::Supported
                                      : core::SensorStatus::Unavailable;
        info.usageStatus.detail = info.usagePercent.detail;

        info.memoryStatus.status =
            (info.vramTotalBytes.value.has_value() && info.vramUsedBytes.value.has_value())
                ? core::SensorStatus::Supported
                : core::SensorStatus::Unavailable;
        info.memoryStatus.detail = info.vramUsedBytes.detail;

        info.temperatureStatus = stateOf(info.temperatureC);
        info.powerStatus = stateOf(info.powerW);
        info.clockStatus = stateOf(info.coreClockMHz);
        info.fanStatus = stateOf(info.fanPercent);
        info.memoryTemperatureStatus.status = info.memoryTemperatureC.value.has_value()
                                                  ? core::SensorStatus::Supported
                                                  : core::SensorStatus::Unavailable;
        info.memoryTemperatureStatus.detail = info.memoryTemperatureC.detail;

        out.push_back(std::move(info));
    }

    // 主卡：优先独显（NVIDIA/AMD），否则第一块。Intel 核显通常没有厂商传感器
    if (!out.empty()) {
        size_t primary = 0;
        for (size_t i = 0; i < out.size(); ++i) {
            if (out[i].vendor == QStringLiteral("NVIDIA") || out[i].vendor == QStringLiteral("AMD")) {
                primary = i;
                break;
            }
        }
        out[primary].isPrimary = true;
    }
}

} // namespace pulse::platform