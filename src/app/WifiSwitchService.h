#pragma once

#include <QObject>

#include "core/wifi/WifiSwitchController.h"

class QThread;

namespace pulse::app {

/// 在独立线程里跑 platform::WifiSwitcher::switchToPreferredBand()（阻塞 2~20 秒），
/// 结果转回 UI 线程。由装配点创建，UI 只拿 core::WifiSwitchController 接口。
class WifiSwitchWorker : public QObject
{
    Q_OBJECT

public:
    WifiSwitchWorker() = default;

public slots:
    void run();

signals:
    void completed(const pulse::core::WifiSwitchResult &result);
};

class WifiSwitchService final : public core::WifiSwitchController
{
    Q_OBJECT

public:
    explicit WifiSwitchService(QObject *parent = nullptr);
    ~WifiSwitchService() override;

    void start() override;
    bool isRunning() const override;

private:
    void handleCompleted(const core::WifiSwitchResult &result);
    void handleThreadFinished();

    QThread *m_thread = nullptr;
    WifiSwitchWorker *m_worker = nullptr;
    core::WifiSwitchResult m_lastResult;
};

} // namespace pulse::app
