#pragma once

#include <memory>

#include <QAtomicInt>
#include <QObject>

#include "core/speedtest/ISpeedTestRunner.h"
#include "core/speedtest/SpeedTestController.h"

class QThread;

namespace pulse::app {

/// 在独立线程里跑一次 core::ISpeedTestRunner::run()，把进度/结果转到 UI 线程。
/// 由装配点（main.cpp）创建，UI 只拿 core::SpeedTestController 接口。
class SpeedTestWorker : public QObject
{
    Q_OBJECT

public:
    SpeedTestWorker(core::ISpeedTestRunner *runner, const QAtomicInt *cancelFlag);

public slots:
    void run();

signals:
    void progressChanged(const pulse::core::SpeedTestProgress &progress);
    void completed(const pulse::core::SpeedTestReport &report);

private:
    core::ISpeedTestRunner *m_runner = nullptr;
    const QAtomicInt *m_cancelFlag = nullptr;
};

class SpeedTestService final : public core::SpeedTestController
{
    Q_OBJECT

public:
    explicit SpeedTestService(std::unique_ptr<core::ISpeedTestRunner> runner, QObject *parent = nullptr);
    ~SpeedTestService() override;

    void start() override;
    void cancel() override;
    bool isRunning() const override;

private:
    void handleCompleted(const core::SpeedTestReport &report);
    void handleThreadFinished();

    std::unique_ptr<core::ISpeedTestRunner> m_runner;
    QThread *m_thread = nullptr;
    SpeedTestWorker *m_worker = nullptr;
    core::SpeedTestReport m_lastReport;
    QAtomicInt m_cancel{0};
};

} // namespace pulse::app
