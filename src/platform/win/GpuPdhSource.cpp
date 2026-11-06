#include "platform/win/GpuPdhSource.h"

#include <map>

#include <QStringList>

#include "platform/win/PdhQuery.h"

namespace pulse::platform {
namespace {

QString luidKey(quint32 low, quint32 high)
{
    return QStringLiteral("luid_0x%1_0x%2")
        .arg(QString::number(high, 16).rightJustified(8, QLatin1Char('0')))
        .arg(QString::number(low, 16).rightJustified(8, QLatin1Char('0')));
}

QString memoryCounterPath(const QString &instanceName)
{
    return QStringLiteral("\\GPU Adapter Memory(%1)\\Dedicated Usage").arg(instanceName);
}

QString engineCounterPath(const QString &instanceName)
{
    return QStringLiteral("\\GPU Engine(%1)\\Utilization Percentage").arg(instanceName);
}

} // namespace

struct GpuPdhSource::Impl {
    detail::PdhQuery query;
    std::vector<GpuAdapterInfo> adapters;
    std::map<QString, PDH_HCOUNTER> engineCounters;   // instanceName -> counter
    std::map<QString, PDH_HCOUNTER> memoryCounters;   // luidKey -> counter
    QStringList lastEngineInstances;
    bool needsPrime = true;
    bool ready = false;
};

GpuPdhSource::GpuPdhSource()
    : m_impl(std::make_unique<Impl>())
{
}

GpuPdhSource::~GpuPdhSource() = default;

bool GpuPdhSource::initialize(const std::vector<GpuAdapterInfo> &adapters, QString *error)
{
    m_impl->adapters = adapters;

    if (!m_impl->query.open(error)) {
        return false;
    }

    // 显存计数器：每个适配器一条，按 LUID 前缀匹配实例名
    const QStringList memoryInstances = detail::enumeratePdhInstances(QStringLiteral("GPU Adapter Memory"));
    for (const auto &adapter : adapters) {
        const QString prefix = adapter.pdhLuidPrefix();
        for (const QString &instance : memoryInstances) {
            if (!instance.startsWith(prefix, Qt::CaseInsensitive)) {
                continue;
            }
            PDH_HCOUNTER counter = nullptr;
            if (m_impl->query.addCounter(memoryCounterPath(instance), &counter, nullptr)) {
                m_impl->memoryCounters[luidKey(adapter.luidLow, adapter.luidHigh)] = counter;
            }
            break;
        }
    }

    m_impl->ready = true;
    return true;
}

bool GpuPdhSource::sample(std::vector<GpuEngineSample> *engines, QString *error)
{
    if (!m_impl->ready) {
        if (error != nullptr) {
            *error = QStringLiteral("GPU PDH source not initialized");
        }
        return false;
    }

    // 引擎实例随进程动态出现/消失：集合变化时重建计数器
    const QStringList instances = detail::enumeratePdhInstances(QStringLiteral("GPU Engine"));
    if (instances != m_impl->lastEngineInstances) {
        for (auto &entry : m_impl->engineCounters) {
            m_impl->query.removeCounter(entry.second);
        }
        m_impl->engineCounters.clear();

        for (const QString &instance : instances) {
            GpuEngineSample meta;
            if (!parseGpuEngineInstance(instance, &meta)) {
                continue;
            }
            PDH_HCOUNTER counter = nullptr;
            if (m_impl->query.addCounter(engineCounterPath(instance), &counter, nullptr)) {
                m_impl->engineCounters[instance] = counter;
            }
        }
        m_impl->lastEngineInstances = instances;
        m_impl->needsPrime = true;   // 新建的计数器需要两次采集
    }

    if (!m_impl->query.collect(error)) {
        return false;
    }

    if (m_impl->needsPrime) {
        m_impl->needsPrime = false;
        return false;   // 本次只是建立基线，不产出数值
    }

    if (engines == nullptr) {
        return false;
    }

    engines->clear();
    engines->reserve(m_impl->engineCounters.size());
    for (const auto &entry : m_impl->engineCounters) {
        GpuEngineSample sample;
        if (!parseGpuEngineInstance(entry.first, &sample)) {
            continue;
        }
        double value = 0.0;
        if (!m_impl->query.doubleValue(entry.second, &value, nullptr)) {
            continue;   // 单个实例失败不影响整体
        }
        sample.utilization = value;
        engines->push_back(sample);
    }
    return true;
}

std::optional<quint64> GpuPdhSource::dedicatedUsage(quint32 luidLow, quint32 luidHigh) const
{
    const auto it = m_impl->memoryCounters.find(luidKey(luidLow, luidHigh));
    if (it == m_impl->memoryCounters.end()) {
        return std::nullopt;
    }
    double bytes = 0.0;
    if (!m_impl->query.doubleValue(it->second, &bytes, nullptr)) {
        return std::nullopt;
    }
    if (bytes < 0.0) {
        return std::nullopt;
    }
    return static_cast<quint64>(bytes);
}

} // namespace pulse::platform