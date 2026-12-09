#include <QtTest>

#include "core/net/NetworkDiagnosis.h"

using namespace pulse::core;

class TestDiagnosis : public QObject
{
    Q_OBJECT

private slots:
    void titlesAndStatusNames();
    void worstStatusPrefersFail();
    void connectivityFailsWithoutGateway();
    void connectivityWarnsOnPartialExternal();
    void connectivityPasses();
    void wlanSkippedOnWired();
    void wlanWarnsOn24GHzAndWeakSignal();
    void protocolFailsOnSelfAssigned();
    void protocolFailsOnDeadProxy();
    void protocolWarnsOnMtu();
    void protocolWarnsWhenBothPacketSizesFail();
    void dnsFailsWhenNothingResolves();
    void dnsWarnsOnHijack();
    void backgroundSkipsWithoutPerProcessStats();
    void backgroundWarnsOnHeavyProcess();
    void backgroundPassesWhenIdle();
    void appFailsWhenCoreServiceStopped();
};

void TestDiagnosis::titlesAndStatusNames()
{
    QCOMPARE(diagnosisCheckTitle(DiagnosisCheck::Connectivity), QStringLiteral("网络连接"));
    QCOMPARE(diagnosisCheckTitle(DiagnosisCheck::WlanQuality), QStringLiteral("WLAN 质量"));
    QCOMPARE(diagnosisCheckTitle(DiagnosisCheck::Protocol), QStringLiteral("网络协议"));
    QCOMPARE(diagnosisCheckTitle(DiagnosisCheck::Dns), QStringLiteral("DNS"));
    QCOMPARE(diagnosisCheckTitle(DiagnosisCheck::BackgroundTraffic), QStringLiteral("后台下载"));
    QCOMPARE(diagnosisCheckTitle(DiagnosisCheck::AppConnectivity), QStringLiteral("应用联网"));
    QCOMPARE(diagnosisStatusName(DiagnosisStatus::Pass), QStringLiteral("通过"));
    QCOMPARE(diagnosisStatusName(DiagnosisStatus::Warn), QStringLiteral("注意"));
    QCOMPARE(diagnosisStatusName(DiagnosisStatus::Fail), QStringLiteral("失败"));
    QCOMPARE(diagnosisStatusName(DiagnosisStatus::Skip), QStringLiteral("跳过"));
}

void TestDiagnosis::worstStatusPrefersFail()
{
    DiagnosisReport report;
    DiagnosisItem pass;
    pass.status = DiagnosisStatus::Pass;
    DiagnosisItem warn;
    warn.status = DiagnosisStatus::Warn;
    report.items = {pass, warn};
    QCOMPARE(report.worstStatus(), DiagnosisStatus::Warn);

    DiagnosisItem fail;
    fail.status = DiagnosisStatus::Fail;
    report.items.append(fail);
    QCOMPARE(report.worstStatus(), DiagnosisStatus::Fail);
}

void TestDiagnosis::connectivityFailsWithoutGateway()
{
    ConnectivityFacts facts;
    facts.adapterUp = true;
    const DiagnosisItem item = judgeConnectivity(facts);
    QCOMPARE(item.status, DiagnosisStatus::Fail);
    QVERIFY(item.summary.contains(QStringLiteral("默认网关")));
}

void TestDiagnosis::connectivityWarnsOnPartialExternal()
{
    ConnectivityFacts facts;
    facts.adapterUp = true;
    facts.gateway = QStringLiteral("192.168.3.1");
    facts.gatewayReachable = true;
    facts.gatewayAvgRttMs = 2;
    facts.externalOk = 2;
    facts.externalTotal = 3;
    const DiagnosisItem item = judgeConnectivity(facts);
    QCOMPARE(item.status, DiagnosisStatus::Warn);
    QVERIFY(item.summary.contains(QStringLiteral("2/3")));
}

void TestDiagnosis::connectivityPasses()
{
    ConnectivityFacts facts;
    facts.adapterUp = true;
    facts.gateway = QStringLiteral("192.168.3.1");
    facts.gatewayReachable = true;
    facts.gatewayAvgRttMs = 3;
    facts.externalOk = 3;
    facts.externalTotal = 3;
    const DiagnosisItem item = judgeConnectivity(facts);
    QCOMPARE(item.status, DiagnosisStatus::Pass);
}

void TestDiagnosis::wlanSkippedOnWired()
{
    WlanFacts facts;
    facts.isWireless = false;
    const DiagnosisItem item = judgeWlanQuality(facts);
    QCOMPARE(item.status, DiagnosisStatus::Skip);
}

void TestDiagnosis::wlanWarnsOn24GHzAndWeakSignal()
{
    WlanFacts facts;
    facts.isWireless = true;
    facts.ssid = QStringLiteral("HUAWEI-004R7F");
    facts.band = WifiBand::Band2_4GHz;
    facts.channel = 1;
    facts.signalQuality = 45;
    facts.lossPercent = 3.0;
    const DiagnosisItem item = judgeWlanQuality(facts);
    QCOMPARE(item.status, DiagnosisStatus::Warn);
    QVERIFY(item.summary.contains(QStringLiteral("2.4 GHz")));
}

void TestDiagnosis::protocolFailsOnSelfAssigned()
{
    ProtocolFacts facts;
    facts.ipv4 = QStringLiteral("169.254.10.20");
    facts.selfAssigned = true;
    facts.hasGateway = true;
    facts.dnsCount = 2;
    const DiagnosisItem item = judgeProtocol(facts);
    QCOMPARE(item.status, DiagnosisStatus::Fail);
    QVERIFY(item.summary.contains(QStringLiteral("169.254")));
}

void TestDiagnosis::protocolFailsOnDeadProxy()
{
    ProtocolFacts facts;
    facts.ipv4 = QStringLiteral("192.168.3.20");
    facts.hasGateway = true;
    facts.dnsCount = 2;
    facts.proxyEnabled = true;
    facts.proxyServer = QStringLiteral("127.0.0.1:7897");
    facts.proxyReachable = false;
    const DiagnosisItem item = judgeProtocol(facts);
    QCOMPARE(item.status, DiagnosisStatus::Fail);
    QVERIFY(item.summary.contains(QStringLiteral("代理")));
}

void TestDiagnosis::protocolWarnsOnMtu()
{
    ProtocolFacts facts;
    facts.ipv4 = QStringLiteral("192.168.3.20");
    facts.hasGateway = true;
    facts.dnsCount = 2;
    facts.mtuTested = true;
    facts.mtuBigOk = false;
    facts.mtuMidOk = true;
    const DiagnosisItem item = judgeProtocol(facts);
    QCOMPARE(item.status, DiagnosisStatus::Warn);
    QVERIFY(item.summary.contains(QStringLiteral("MTU")));
}

void TestDiagnosis::protocolWarnsWhenBothPacketSizesFail()
{
    ProtocolFacts facts;
    facts.ipv4 = QStringLiteral("192.168.3.20");
    facts.hasGateway = true;
    facts.dnsCount = 2;
    facts.mtuTested = true;
    facts.mtuBigOk = false;
    facts.mtuMidOk = false;
    const DiagnosisItem item = judgeProtocol(facts);
    QCOMPARE(item.status, DiagnosisStatus::Warn);
    QVERIFY(item.summary.contains(QStringLiteral("中等包")));
}

void TestDiagnosis::dnsFailsWhenNothingResolves()
{
    DnsFacts facts;
    facts.total = 4;
    facts.resolved = 0;
    facts.avgMs = 900;
    const DiagnosisItem item = judgeDns(facts);
    QCOMPARE(item.status, DiagnosisStatus::Fail);
}

void TestDiagnosis::dnsWarnsOnHijack()
{
    DnsFacts facts;
    facts.total = 4;
    facts.resolved = 4;
    facts.avgMs = 20;
    facts.hijackSuspected = true;
    facts.hijackDetail = QStringLiteral("cdn.npmmirror.com 被解析到 10.0.0.1");
    const DiagnosisItem item = judgeDns(facts);
    QCOMPARE(item.status, DiagnosisStatus::Warn);
    QVERIFY(item.summary.contains(QStringLiteral("公共 DNS")));
}

void TestDiagnosis::backgroundSkipsWithoutPerProcessStats()
{
    BackgroundFacts facts;
    facts.trafficSampled = false;
    facts.totalRxBytesPerSec = 2048.0;
    const DiagnosisItem item = judgeBackgroundTraffic(facts);
    QCOMPARE(item.status, DiagnosisStatus::Skip);
}

void TestDiagnosis::backgroundWarnsOnHeavyProcess()
{
    BackgroundFacts facts;
    facts.trafficSampled = true;
    facts.totalRxBytesPerSec = 8.0 * 1024.0 * 1024.0;
    const DiagnosisItem item = judgeBackgroundTraffic(facts);
    QCOMPARE(item.status, DiagnosisStatus::Warn);
    QVERIFY(item.summary.contains(QStringLiteral("持续后台流量")));
}

void TestDiagnosis::backgroundPassesWhenIdle()
{
    BackgroundFacts facts;
    facts.trafficSampled = true;
    facts.totalRxBytesPerSec = 12.0 * 1024.0;
    facts.totalTxBytesPerSec = 3.0 * 1024.0;
    const DiagnosisItem item = judgeBackgroundTraffic(facts);
    QCOMPARE(item.status, DiagnosisStatus::Pass);
}

void TestDiagnosis::appFailsWhenCoreServiceStopped()
{
    AppConnectivityFacts facts;
    facts.stoppedCoreServices = {QStringLiteral("Dnscache")};
    facts.establishedConnections = 12;
    const DiagnosisItem item = judgeAppConnectivity(facts);
    QCOMPARE(item.status, DiagnosisStatus::Fail);
}

QTEST_MAIN(TestDiagnosis)
#include "tst_diagnosis.moc"
