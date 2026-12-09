#include "app/MonitorService.h"

#include <QMetaObject>
#include <QMetaType>
#include <QThread>

#include "app/SamplerWorker.h"
#include "core/provider/ICpuProvider.h"
#include "core/provider/IGpuProvider.h"
#include "core/provider/INetworkProvider.h"
#include "core/provider/IPowerProvider.h"
#include "core/provider/IStorageProvider.h"
#include "core/provider/IMemoryProvider.h"

namespace pulse::app {

MonitorService::MonitorService(std::unique_ptr<core::ICpuProvider> cpuProvider,
                               std::unique_ptr<core::IMemoryProvider> memoryProvider,
                               std::unique_ptr<core::IGpuProvider> gpuProvider,
                               std::unique_ptr<core::IStorageProvider> storageProvider,
                               std::unique_ptr<core::INetworkProvider> networkProvider,
                               std::unique_ptr<core::IPowerProvider> powerProvider,
                               QObject *parent)
    : QObject(parent)
    , m_thread(new QThread(this))
    , m_worker(new SamplerWorker(std::move(cpuProvider), std::move(memoryProvider),
                                 std::move(gpuProvider), std::move(storageProvider),
                                 std::move(networkProvider), std::move(powerProvider)))
{
    qRegisterMetaType<pulse::core::SystemSnapshot>("pulse::core::SystemSnapshot");
    qRegisterMetaType<pulse::core::ConnectivityInfo>("pulse::core::ConnectivityInfo");
    m_thread->setObjectName(QStringLiteral("PulseSampler"));
    m_worker->moveToThread(m_thread);

    connect(m_worker, &SamplerWorker::snapshotReady, this, &MonitorService::snapshotReady,
            Qt::QueuedConnection);
    connect(m_worker, &SamplerWorker::failed, this, &MonitorService::samplingFailed,
            Qt::QueuedConnection);
}

MonitorService::~MonitorService()
{
    stop();
    delete m_worker; // 此时线程已停止，worker 不再被事件循环使用
    m_worker = nullptr;
}

bool MonitorService::isRunning() const
{
    return m_thread != nullptr && m_thread->isRunning();
}

void MonitorService::setConnectivityInfo(const core::ConnectivityInfo &info)
{
    if (!isRunning()) {
        return;
    }
    QMetaObject::invokeMethod(m_worker, "setConnectivity", Qt::QueuedConnection,
                              Q_ARG(pulse::core::ConnectivityInfo, info));
}

void MonitorService::start()
{
    if (isRunning()) {
        return;
    }
    m_thread->start();
    QMetaObject::invokeMethod(m_worker, "start", Qt::QueuedConnection,
                              Q_ARG(int, m_intervalMs));
}

void MonitorService::stop()
{
    if (m_thread == nullptr || !m_thread->isRunning()) {
        return;
    }
    if (QThread::currentThread() != m_thread) {
        QMetaObject::invokeMethod(m_worker, "stop", Qt::BlockingQueuedConnection);
    }
    m_thread->quit();
    if (!m_thread->wait(3000)) {
        // 超时不强杀线程，只记录；后续由上层决定是否退出
        qWarning("Pulse: sampler thread did not stop within 3s");
    }
}

void MonitorService::setIntervalMs(int intervalMs)
{
    m_intervalMs = intervalMs;
    if (m_worker != nullptr && isRunning()) {
        QMetaObject::invokeMethod(m_worker, "setInterval", Qt::QueuedConnection,
                                  Q_ARG(int, intervalMs));
    }
}

} // namespace pulse::app