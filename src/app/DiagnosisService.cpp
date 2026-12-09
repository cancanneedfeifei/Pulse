#include "app/DiagnosisService.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QMetaType>
#include <QThread>

#include <cmath>

#include "platform/win/DiagnosisProbe.h"
#include "platform/win/NetworkDiagnostics.h"
#include "platform/win/WifiLink.h"

namespace pulse::app {
namespace {

constexpr int kTotalChecks = 6;
constexpr int kGatewayPingCount = 4;
constexpr int kGatewayPingTimeoutMs = 700;
constexpr int kWlanPingCount = 10;
constexpr int kWlanPingTimeoutMs = 400;
constexpr int kTcpProbeTimeoutMs = 2500;
constexpr int kBackgroundWindowMs = 1500;
/// 单项最快 320 ms 才出结果：够 UI 转一圈，又不至于让「逐项检测」看起来是瞬间刷完。
constexpr int kMinStepVisibleMs = 320;

struct ExternalTarget {
    const char *host;
    quint16 port;
};

const ExternalTarget kExternalTargets[] = {
    {"cdn.npmmirror.com", 443},
    {"www.microsoft.com", 443},
    {"speed.cloudflare.com", 443},
};

const QStringList kDnsHosts = {
    QStringLiteral("www.baidu.com"),
    QStringLiteral("cdn.npmmirror.com"),
    QStringLiteral("www.microsoft.com"),
    QStringLiteral("speed.cloudflare.com"),
};

const QStringList kCoreServices = {
    QStringLiteral("Dnscache"),
    QStringLiteral("WlanSvc"),
    QStringLiteral("NlaSvc"),
    QStringLiteral("WinHttpAutoProxySvc"),
};

const QStringList kPublicDnsServers = {
    QStringLiteral("223.5.5.5"),
    QStringLiteral("1.1.1.1"),
};

bool isSuspiciousAddress(const QString &address)
{
    if (address.isEmpty() || address == QStringLiteral("0.0.0.0")) {
        return true;
    }
    if (address.startsWith(QStringLiteral("169.254.")) || address.startsWith(QStringLiteral("127."))) {
        return true;
    }
    if (address.startsWith(QStringLiteral("10.")) || address.startsWith(QStringLiteral("192.168."))) {
        return true;
    }
    return false;
}

}  // namespace

void DiagnosisWorker::run()
{
    core::DiagnosisReport report;
    report.items.reserve(kTotalChecks);

    int finished = 0;
    const auto step = [&](const core::DiagnosisItem &item) {
        emit itemReady(static_cast<int>(report.items.size()), item);
        report.items.append(item);
        ++finished;
        emit progress(finished, kTotalChecks);
    };
    const auto stopRequested = [this] { return m_cancelled.load(); };
    const auto pace = [](const QElapsedTimer &timer) {
        const qint64 elapsed = timer.elapsed();
        if (elapsed < kMinStepVisibleMs) {
            QThread::msleep(static_cast<unsigned long>(kMinStepVisibleMs - elapsed));
        }
    };

    try {
        const platform::AdapterFacts adapter = platform::DiagnosisProbe::adapterFacts();

        // ---- 1. 网络连接 ----
        emit itemStarted(0);
        QElapsedTimer stepTimer;
        stepTimer.start();
        core::ConnectivityFacts connectivity;
        connectivity.adapterUp = adapter.anyUp;
        connectivity.adapterName = adapter.name;
        connectivity.gateway = adapter.gateway;
        if (!adapter.gateway.isEmpty()) {
            const platform::PingResult ping =
                platform::DiagnosisProbe::ping(adapter.gateway, kGatewayPingCount, kGatewayPingTimeoutMs);
            connectivity.gatewayReachable = ping.ok;
            connectivity.gatewayAvgRttMs = ping.avgRttMs;
        }
        for (const ExternalTarget &target : kExternalTargets) {
            ++connectivity.externalTotal;
            if (stopRequested()) {
                emit cancelled();
                return;
            }
            if (platform::DiagnosisProbe::tcpConnect(QString::fromLatin1(target.host), target.port, kTcpProbeTimeoutMs)) {
                ++connectivity.externalOk;
            }
        }
        pace(stepTimer);
        step(core::judgeConnectivity(connectivity));
        if (stopRequested()) {
            emit cancelled();
            return;
        }

        // ---- 2. WLAN 质量 ----
        emit itemStarted(1);
        stepTimer.restart();
        core::WlanFacts wlan;
        if (const auto link = platform::WifiLink::query(); link.has_value() && link->connected) {
            wlan.isWireless = true;
            wlan.ssid = link->ssid;
            wlan.band = link->band;
            wlan.channel = link->channel;
            wlan.radioType = link->radioType;
            wlan.signalQuality = link->signalQuality;
            if (!adapter.gateway.isEmpty()) {
                const platform::PingResult ping =
                    platform::DiagnosisProbe::ping(adapter.gateway, kWlanPingCount, kWlanPingTimeoutMs);
                wlan.lossPercent = ping.lossPercent;
                if (ping.received > 0) {
                    wlan.rttSpreadMs = ping.maxRttMs - ping.minRttMs;
                }
            }
            wlan.sameChannelAps = platform::DiagnosisProbe::sameChannelApCount(link->ssid, link->channel);
        }
        pace(stepTimer);
        step(core::judgeWlanQuality(wlan));
        if (stopRequested()) {
            emit cancelled();
            return;
        }

        // ---- 3. 网络协议 ----
        emit itemStarted(2);
        stepTimer.restart();
        core::ProtocolFacts protocol;
        protocol.ipv4 = adapter.ipv4;
        protocol.selfAssigned = adapter.ipv4.startsWith(QStringLiteral("169.254."));
        protocol.hasGateway = !adapter.gateway.isEmpty();
        protocol.dnsCount = adapter.dnsServers.size();
        const core::ConnectivityInfo proxy = platform::NetworkDiagnostics::probe();
        protocol.proxyEnabled = proxy.proxyMode != core::ProxyMode::Disabled;
        protocol.proxyServer = proxy.proxyServer;
        protocol.proxyReachable = proxy.proxyReachable;
        if (!adapter.gateway.isEmpty()) {
            // 路径 MTU 只对公网有意义：网关这一跳通常是 1500，看的是出口链路。
            const QString mtuHost = QStringLiteral("223.5.5.5");
            protocol.mtuTested = true;
            protocol.mtuBigOk = platform::DiagnosisProbe::ping(mtuHost, 1, 900, true, 1472).ok;
            if (!protocol.mtuBigOk) {
                protocol.mtuMidOk = platform::DiagnosisProbe::ping(mtuHost, 1, 900, true, 1400).ok;
            }
        }
        pace(stepTimer);
        step(core::judgeProtocol(protocol));
        if (stopRequested()) {
            emit cancelled();
            return;
        }

        // ---- 4. DNS ----
        emit itemStarted(3);
        stepTimer.restart();
        core::DnsFacts dnsFacts;
        dnsFacts.total = kDnsHosts.size();
        qint64 totalMs = 0;
        int counted = 0;
        QString hijackDetail;
        QString resolvedHost;
        QStringList systemAddresses;
        for (const QString &host : kDnsHosts) {
            if (stopRequested()) {
                emit cancelled();
                return;
            }
            const platform::DnsResult answer = platform::DiagnosisProbe::resolveSystem(host);
            totalMs += answer.elapsedMs;
            ++counted;
            if (!answer.ok) {
                continue;
            }
            ++dnsFacts.resolved;
            for (const QString &address : answer.addresses) {
                if (isSuspiciousAddress(address) && hijackDetail.isEmpty()) {
                    hijackDetail = QStringLiteral("%1 被解析到 %2").arg(host, address);
                }
            }
            if (resolvedHost.isEmpty()) {
                resolvedHost = host;
                systemAddresses = answer.addresses;
            }
        }
        dnsFacts.avgMs = counted > 0 ? static_cast<int>(totalMs / counted) : 0;

        // 与公共 DNS 对比：只在系统解析成功时做一次，避免拖长诊断时间。
        if (!resolvedHost.isEmpty() && !stopRequested()) {
            for (const QString &server : kPublicDnsServers) {
                const platform::DnsResult publicAnswer =
                    platform::DiagnosisProbe::resolveVia(server, resolvedHost, 1500);
                if (!publicAnswer.ok) {
                    continue;
                }
                bool overlap = false;
                for (const QString &address : publicAnswer.addresses) {
                    if (systemAddresses.contains(address)) {
                        overlap = true;
                        break;
                    }
                }
                if (!overlap) {
                    dnsFacts.hijackSuspected = true;
                    hijackDetail = QStringLiteral("%1 系统解析 %2 / %3 解析 %4")
                                       .arg(resolvedHost, systemAddresses.join(QLatin1Char(',')), server,
                                            publicAnswer.addresses.join(QLatin1Char(',')));
                }
                break;
            }
        }
        dnsFacts.hijackDetail = hijackDetail;
        pace(stepTimer);
        step(core::judgeDns(dnsFacts));
        if (stopRequested()) {
            emit cancelled();
            return;
        }

        // ---- 5. 后台下载 ----
        emit itemStarted(4);
        stepTimer.restart();
        // Windows 没有免提权的按进程流量来源（ESTATS 需要逐连接开启收集），
        // 因此这里只测「网卡总流量」的持续值，判为后台下载的依据是持续占用带宽。
        core::BackgroundFacts background;
        const platform::TrafficSample before = platform::DiagnosisProbe::interfaceTraffic();
        QThread::msleep(static_cast<unsigned long>(kBackgroundWindowMs));
        const platform::TrafficSample after = platform::DiagnosisProbe::interfaceTraffic();
        if (before.ok && after.ok && after.rxBytes >= before.rxBytes && after.txBytes >= before.txBytes) {
            const double seconds = static_cast<double>(kBackgroundWindowMs) / 1000.0;
            background.trafficSampled = true;
            background.totalRxBytesPerSec = static_cast<double>(after.rxBytes - before.rxBytes) / seconds;
            background.totalTxBytesPerSec = static_cast<double>(after.txBytes - before.txBytes) / seconds;
        }
        pace(stepTimer);
        step(core::judgeBackgroundTraffic(background));
        if (stopRequested()) {
            emit cancelled();
            return;
        }

        // ---- 6. 应用联网 ----
        emit itemStarted(5);
        stepTimer.restart();
        core::AppConnectivityFacts appFacts;
        const QVector<platform::ServiceState> services = platform::DiagnosisProbe::queryServices(kCoreServices);
        for (const platform::ServiceState &service : services) {
            if (!service.running) {
                appFacts.stoppedCoreServices << service.name;
            }
        }
        appFacts.suspiciousHosts = platform::DiagnosisProbe::suspiciousHostsEntries();
        appFacts.establishedConnections = platform::DiagnosisProbe::establishedConnectionCount();
        pace(stepTimer);
        step(core::judgeAppConnectivity(appFacts));
    } catch (...) {
        // 探测异常不应让线程函数逃逸异常（AGENTS §7.2）。
        core::DiagnosisItem item;
        item.check = core::DiagnosisCheck::Connectivity;
        item.status = core::DiagnosisStatus::Fail;
        item.summary = QStringLiteral("诊断过程中出现异常，结果不完整");
        step(item);
    }

    report.finishedAtMs = QDateTime::currentMSecsSinceEpoch();
    emit completed(report);
}

DiagnosisService::DiagnosisService(QObject *parent)
    : core::DiagnosisController(parent)
{
    qRegisterMetaType<core::DiagnosisReport>("pulse::core::DiagnosisReport");
}

DiagnosisService::~DiagnosisService()
{
    if (m_thread != nullptr) {
        if (m_worker != nullptr) {
            m_worker->requestCancel();
        }
        m_thread->quit();
        m_thread->wait(3000);
        delete m_worker;
        m_worker = nullptr;
        delete m_thread;
        m_thread = nullptr;
    }
}

bool DiagnosisService::isRunning() const
{
    return m_thread != nullptr;
}

void DiagnosisService::start()
{
    if (m_thread != nullptr) {
        return;
    }
    m_thread = new QThread();
    m_worker = new DiagnosisWorker();
    m_worker->moveToThread(m_thread);

    connect(m_thread, &QThread::started, m_worker, &DiagnosisWorker::run);
    connect(m_worker, &DiagnosisWorker::itemStarted, this, &DiagnosisController::itemStarted, Qt::QueuedConnection);
    connect(m_worker, &DiagnosisWorker::itemReady, this, &DiagnosisController::itemReady, Qt::QueuedConnection);
    connect(m_worker, &DiagnosisWorker::progress, this, &DiagnosisController::progress, Qt::QueuedConnection);
    connect(m_worker, &DiagnosisWorker::completed, this, &DiagnosisService::handleCompleted, Qt::QueuedConnection);
    connect(m_worker, &DiagnosisWorker::cancelled, this, &DiagnosisService::handleCancelled, Qt::QueuedConnection);
    connect(m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    connect(m_thread, &QThread::finished, this, &DiagnosisService::handleThreadFinished);

    m_thread->start();
}

void DiagnosisService::cancel()
{
    if (m_worker != nullptr) {
        // run() 会一直占住工作线程的事件循环，QueuedConnection 要等它跑完才投递，
        // 所以这里直接写原子标志（requestCancel 只做 store，跨线程安全）。
        m_worker->requestCancel();
    }
}

void DiagnosisService::handleCompleted(const core::DiagnosisReport &report)
{
    m_lastReport = report;
    if (m_thread != nullptr) {
        m_thread->quit();
    }
}

void DiagnosisService::handleCancelled()
{
    if (m_thread != nullptr) {
        m_thread->quit();
    }
}

void DiagnosisService::handleThreadFinished()
{
    if (m_thread != nullptr) {
        m_thread->deleteLater();
        m_thread = nullptr;
    }
    m_worker = nullptr;
    if (m_lastReport.items.size() == kTotalChecks) {
        emit finished(m_lastReport);
        m_lastReport = core::DiagnosisReport{};
    } else {
        emit cancelled();
    }
}

}  // namespace pulse::app
