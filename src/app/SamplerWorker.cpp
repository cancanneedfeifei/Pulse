#include "app/SamplerWorker.h"

#include <QDateTime>
#include <QTimer>

#include "core/provider/ICpuProvider.h"
#include "core/provider/IGpuProvider.h"
#include "core/provider/IMemoryProvider.h"

namespace pulse::app {
namespace {
constexpr int kMinIntervalMs = 100;
} // namespace

SamplerWorker::SamplerWorker(std::unique_ptr<core::ICpuProvider> cpuProvider,
                             std::unique_ptr<core::IMemoryProvider> memoryProvider,
                             std::unique_ptr<core::IGpuProvider> gpuProvider,
                             QObject *parent)
    : QObject(parent)
    , m_cpuProvider(std::move(cpuProvider))
    , m_memoryProvider(std::move(memoryProvider))
    , m_gpuProvider(std::move(gpuProvider))
{
}

SamplerWorker::~SamplerWorker() = default;

void SamplerWorker::start(int intervalMs)
{
    QString error;
    const bool cpuOk = (m_cpuProvider != nullptr) && m_cpuProvider->initialize(&error);
    if (!cpuOk) {
        m_initError = error.isEmpty() ? QStringLiteral("cpu provider unavailable") : error;
        emit failed(m_initError);
        return;
    }

    QString memoryError;
    if (m_memoryProvider == nullptr || !m_memoryProvider->initialize(&memoryError)) {
        m_initError = memoryError.isEmpty() ? QStringLiteral("memory provider unavailable")
                                            : memoryError;
        emit failed(m_initError);
        return;
    }

    // GPU 是可选能力：初始化失败不影响 CPU/内存采样
    if (m_gpuProvider != nullptr) {
        QString gpuError;
        if (!m_gpuProvider->initialize(&gpuError)) {
            m_gpuProvider.reset();
        }
    }

    m_ready = true;

    if (m_timer == nullptr) {
        // QTimer 必须在所属线程创建
        m_timer = new QTimer(this);
        connect(m_timer, &QTimer::timeout, this, &SamplerWorker::tick);
    }
    m_timer->setInterval(qMax(kMinIntervalMs, intervalMs));
    m_timer->start();

    tick(); // 立即给出一帧，避免首屏空白
}

void SamplerWorker::stop()
{
    if (m_timer != nullptr) {
        m_timer->stop();
    }
}

void SamplerWorker::setInterval(int intervalMs)
{
    if (m_timer != nullptr) {
        m_timer->setInterval(qMax(kMinIntervalMs, intervalMs));
    }
}

void SamplerWorker::tick()
{
    if (!m_ready) {
        return;
    }

    core::SystemSnapshot snapshot;
    snapshot.timestampMs = QDateTime::currentMSecsSinceEpoch();

    m_cpuProvider->sample(snapshot.cpu);
    m_memoryProvider->sample(snapshot.memory);
    if (m_gpuProvider != nullptr) {
        m_gpuProvider->sample(snapshot.gpus);
    }

    emit snapshotReady(snapshot);
}

} // namespace pulse::app