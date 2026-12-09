#include "app/ConnectivityService.h"

#include <QMetaObject>
#include <QThread>
#include <QTimer>

#include "platform/win/NetworkDiagnostics.h"

namespace pulse::app {

namespace {
constexpr int kProbeIntervalMs = 10000;
} // namespace

void ConnectivityWorker::start()
{
    if (m_timer != nullptr) {
        return;
    }
    m_timer = new QTimer(this);
    m_timer->setInterval(kProbeIntervalMs);
    connect(m_timer, &QTimer::timeout, this, &ConnectivityWorker::probeOnce);
    m_timer->start();
    probeOnce();   // 立即探测一次，避免首屏空窗
}

void ConnectivityWorker::stop()
{
    if (m_timer != nullptr) {
        m_timer->stop();
        delete m_timer;
        m_timer = nullptr;
    }
}

void ConnectivityWorker::probeOnce()
{
    pulse::core::ConnectivityInfo info;
    try {
        info = platform::NetworkDiagnostics::probe();
    } catch (...) {
        info = pulse::core::ConnectivityInfo{};
    }
    emit updated(info);
}

ConnectivityService::ConnectivityService(QObject *parent)
    : QObject(parent)
{
    qRegisterMetaType<pulse::core::ConnectivityInfo>("pulse::core::ConnectivityInfo");
}

ConnectivityService::~ConnectivityService()
{
    stop();
}

void ConnectivityService::start()
{
    if (m_thread != nullptr) {
        return;
    }

    m_thread = new QThread();
    m_worker = new ConnectivityWorker();
    m_worker->moveToThread(m_thread);

    connect(m_thread, &QThread::started, m_worker, &ConnectivityWorker::start);
    connect(m_worker, &ConnectivityWorker::updated, this, &ConnectivityService::updated,
            Qt::QueuedConnection);

    m_thread->start();
}

void ConnectivityService::stop()
{
    if (m_thread == nullptr) {
        return;
    }

    QThread *thread = m_thread;
    ConnectivityWorker *worker = m_worker;
    m_thread = nullptr;
    m_worker = nullptr;

    QMetaObject::invokeMethod(worker, "stop", Qt::BlockingQueuedConnection);
    thread->quit();
    thread->wait(3000);

    delete worker;
    delete thread;
}

} // namespace pulse::app
