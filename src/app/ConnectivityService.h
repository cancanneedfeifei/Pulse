#pragma once

#include <QObject>

#include "core/model/SystemSnapshot.h"

class QThread;
class QTimer;

namespace pulse::app {

/// 探测工作对象：只在自己的线程里跑，周期读取代理/网关状态。
class ConnectivityWorker : public QObject
{
    Q_OBJECT

public slots:
    void start();
    void stop();

signals:
    void updated(const pulse::core::ConnectivityInfo &info);

private:
    void probeOnce();

    QTimer *m_timer = nullptr;
};

/// 连接状态服务：持有 1 个探测线程（10 s 一次），结果经队列信号转发给装配点。
class ConnectivityService : public QObject
{
    Q_OBJECT

public:
    explicit ConnectivityService(QObject *parent = nullptr);
    ~ConnectivityService() override;

    void start();
    void stop();

signals:
    void updated(const pulse::core::ConnectivityInfo &info);

private:
    QThread *m_thread = nullptr;
    ConnectivityWorker *m_worker = nullptr;
};

} // namespace pulse::app
