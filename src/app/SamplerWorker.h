#pragma once

#include <memory>

#include <QObject>
#include <QString>

#include "core/model/SystemSnapshot.h"

class QTimer;

namespace pulse::core {
class ICpuProvider;
class IMemoryProvider;
class IGpuProvider;
class IStorageProvider;
class INetworkProvider;
class IPowerProvider;
} // namespace pulse::core

namespace pulse::app {

/// 采集循环：只在这个对象所属的线程里运行（由 MonitorService 放进 QThread）。
class SamplerWorker : public QObject
{
    Q_OBJECT

public:
    SamplerWorker(std::unique_ptr<core::ICpuProvider> cpuProvider,
                  std::unique_ptr<core::IMemoryProvider> memoryProvider,
                  std::unique_ptr<core::IGpuProvider> gpuProvider,
                  std::unique_ptr<core::IStorageProvider> storageProvider,
                  std::unique_ptr<core::INetworkProvider> networkProvider,
                  std::unique_ptr<core::IPowerProvider> powerProvider,
                  QObject *parent = nullptr);
    ~SamplerWorker() override;

public slots:
    void start(int intervalMs);
    void stop();
    void setInterval(int intervalMs);

    /// 由 MonitorService 转发（跨线程队列调用）：连接状态由独立探测服务产出，
    /// 这里只保存最新值，随下一次快照一起下发。
    void setConnectivity(const pulse::core::ConnectivityInfo &info);

signals:
    void snapshotReady(const pulse::core::SystemSnapshot &snapshot);
    void failed(const QString &reason);

private:
    void tick();

    std::unique_ptr<core::ICpuProvider> m_cpuProvider;
    std::unique_ptr<core::IMemoryProvider> m_memoryProvider;
    std::unique_ptr<core::IGpuProvider> m_gpuProvider;
    std::unique_ptr<core::IStorageProvider> m_storageProvider;
    std::unique_ptr<core::INetworkProvider> m_networkProvider;
    std::unique_ptr<core::IPowerProvider> m_powerProvider;
    QTimer *m_timer = nullptr;
    bool m_ready = false;
    QString m_initError;
    core::ConnectivityInfo m_connectivity;
};

} // namespace pulse::app