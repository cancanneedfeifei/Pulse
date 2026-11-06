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
                  QObject *parent = nullptr);
    ~SamplerWorker() override;

public slots:
    void start(int intervalMs);
    void stop();
    void setInterval(int intervalMs);

signals:
    void snapshotReady(const pulse::core::SystemSnapshot &snapshot);
    void failed(const QString &reason);

private:
    void tick();

    std::unique_ptr<core::ICpuProvider> m_cpuProvider;
    std::unique_ptr<core::IMemoryProvider> m_memoryProvider;
    std::unique_ptr<core::IGpuProvider> m_gpuProvider;
    QTimer *m_timer = nullptr;
    bool m_ready = false;
    QString m_initError;
};

} // namespace pulse::app