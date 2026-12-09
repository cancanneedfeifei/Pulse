#pragma once

#include <memory>

#include <QObject>

#include "core/model/SystemSnapshot.h"

class QThread;

namespace pulse::core {
class ICpuProvider;
class IMemoryProvider;
class IGpuProvider;
class IStorageProvider;
class INetworkProvider;
class IPowerProvider;
} // namespace pulse::core

namespace pulse::app {

class SamplerWorker;

/// 采样服务：持有 1 个 QThread，把 SamplerWorker 放进去，按周期产出快照。
/// UI 线程只接收 snapshotReady 信号，绝不直接调用 worker。
class MonitorService : public QObject
{
    Q_OBJECT

public:
    MonitorService(std::unique_ptr<core::ICpuProvider> cpuProvider,
                   std::unique_ptr<core::IMemoryProvider> memoryProvider,
                   std::unique_ptr<core::IGpuProvider> gpuProvider,
                   std::unique_ptr<core::IStorageProvider> storageProvider,
                   std::unique_ptr<core::INetworkProvider> networkProvider,
                   std::unique_ptr<core::IPowerProvider> powerProvider,
                   QObject *parent = nullptr);
    ~MonitorService() override;

    void start();
    void stop();
    bool isRunning() const;

    int intervalMs() const { return m_intervalMs; }
    void setIntervalMs(int intervalMs);

    /// 连接状态由独立的探测服务产出，这里跨线程转发给采样线程，
    /// 随下一次快照一起下发（保证 UI 只消费一种数据源）。
    void setConnectivityInfo(const core::ConnectivityInfo &info);

signals:
    void snapshotReady(const pulse::core::SystemSnapshot &snapshot);
    void samplingFailed(const QString &reason);

private:
    QThread *m_thread = nullptr;
    SamplerWorker *m_worker = nullptr;
    int m_intervalMs = 1000;
};

} // namespace pulse::app