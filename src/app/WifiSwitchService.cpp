#include "app/WifiSwitchService.h"

#include <QMetaType>
#include <QThread>

#include "platform/win/WifiSwitcher.h"

namespace pulse::app {

void WifiSwitchWorker::run()
{
    core::WifiSwitchResult result;
    try {
        const auto switched = platform::WifiSwitcher::switchToPreferredBand();
        result.ok = switched.ok;
        result.alreadyPreferred = switched.alreadyPreferred;
        result.message = switched.message;
    } catch (...) {
        result.ok = false;
        result.message = QStringLiteral("切换线程异常");
    }
    emit completed(result);
}

WifiSwitchService::WifiSwitchService(QObject *parent)
    : core::WifiSwitchController(parent)
{
    qRegisterMetaType<core::WifiSwitchResult>("pulse::core::WifiSwitchResult");
}

WifiSwitchService::~WifiSwitchService()
{
    if (m_thread != nullptr) {
        m_thread->quit();
        m_thread->wait(25000);
        delete m_worker;
        m_worker = nullptr;
        delete m_thread;
        m_thread = nullptr;
    }
}

bool WifiSwitchService::isRunning() const
{
    return m_thread != nullptr;
}

void WifiSwitchService::start()
{
    if (m_thread != nullptr) {
        return;   // 正在切换
    }

    m_lastResult = core::WifiSwitchResult{};
    m_thread = new QThread();
    m_worker = new WifiSwitchWorker();
    m_worker->moveToThread(m_thread);

    connect(m_thread, &QThread::started, m_worker, &WifiSwitchWorker::run);
    connect(m_worker, &WifiSwitchWorker::completed, this, &WifiSwitchService::handleCompleted,
            Qt::QueuedConnection);
    connect(m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    connect(m_thread, &QThread::finished, this, &WifiSwitchService::handleThreadFinished);

    m_thread->start();
}

void WifiSwitchService::handleCompleted(const core::WifiSwitchResult &result)
{
    m_lastResult = result;
    if (m_thread != nullptr) {
        m_thread->quit();
    }
}

void WifiSwitchService::handleThreadFinished()
{
    if (m_thread != nullptr) {
        m_thread->deleteLater();
        m_thread = nullptr;
    }
    m_worker = nullptr;
    emit finished(m_lastResult);
}

} // namespace pulse::app
