#include "app/SpeedTestService.h"

#include <QMetaType>
#include <QThread>

#include "core/speedtest/ISpeedTestRunner.h"

namespace pulse::app {

SpeedTestWorker::SpeedTestWorker(core::ISpeedTestRunner *runner, const QAtomicInt *cancelFlag)
    : m_runner(runner)
    , m_cancelFlag(cancelFlag)
{
}

void SpeedTestWorker::run()
{
    core::SpeedTestReport report;
    if (m_runner == nullptr || m_cancelFlag == nullptr) {
        report.error = QStringLiteral("测速执行器缺失");
        emit completed(report);
        return;
    }

    const auto onProgress = [this](const core::SpeedTestProgress &progress) {
        emit progressChanged(progress);
    };
    const auto isCancelled = [this]() { return m_cancelFlag->loadAcquire() != 0; };

    // 线程入口：异常不得逃逸
    try {
        report = m_runner->run(onProgress, isCancelled);
    } catch (...) {
        report = core::SpeedTestReport{};
        report.error = QStringLiteral("测速线程异常");
    }
    emit completed(report);
}

SpeedTestService::SpeedTestService(std::unique_ptr<core::ISpeedTestRunner> runner, QObject *parent)
    : core::SpeedTestController(parent)
    , m_runner(std::move(runner))
{
    qRegisterMetaType<core::SpeedTestProgress>("pulse::core::SpeedTestProgress");
    qRegisterMetaType<core::SpeedTestReport>("pulse::core::SpeedTestReport");
}

SpeedTestService::~SpeedTestService()
{
    m_cancel.storeRelease(1);
    if (m_thread != nullptr) {
        m_thread->quit();
        m_thread->wait(10000);
        delete m_worker;
        m_worker = nullptr;
        delete m_thread;
        m_thread = nullptr;
    }
}

bool SpeedTestService::isRunning() const
{
    return m_thread != nullptr;
}

void SpeedTestService::start()
{
    if (m_thread != nullptr) {
        return;   // 已在测速
    }

    m_cancel.storeRelease(0);
    m_lastReport = core::SpeedTestReport{};

    m_thread = new QThread();
    m_worker = new SpeedTestWorker(m_runner.get(), &m_cancel);
    m_worker->moveToThread(m_thread);

    connect(m_thread, &QThread::started, m_worker, &SpeedTestWorker::run);
    connect(m_worker, &SpeedTestWorker::progressChanged, this, &SpeedTestController::progress,
            Qt::QueuedConnection);
    connect(m_worker, &SpeedTestWorker::completed, this, &SpeedTestService::handleCompleted,
            Qt::QueuedConnection);

    // 线程退出后由事件循环回收 worker（deleteLater 在 run() 返回后执行）
    connect(m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    connect(m_thread, &QThread::finished, this, &SpeedTestService::handleThreadFinished);

    m_thread->start();
}

void SpeedTestService::cancel()
{
    m_cancel.storeRelease(1);
}

void SpeedTestService::handleCompleted(const core::SpeedTestReport &report)
{
    m_lastReport = report;
    if (m_thread != nullptr) {
        m_thread->quit();
    }
}

void SpeedTestService::handleThreadFinished()
{
    if (m_thread != nullptr) {
        m_thread->deleteLater();
        m_thread = nullptr;
    }
    m_worker = nullptr;
    emit finished(m_lastReport);
}

} // namespace pulse::app
