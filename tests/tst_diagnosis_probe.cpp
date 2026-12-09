#include <QtTest>

#include "platform/win/DiagnosisProbe.h"

using namespace pulse::platform;

/// 只覆盖本机确定性的行为（回环、本机配置、服务状态），不依赖外网。
class TestDiagnosisProbe : public QObject
{
    Q_OBJECT

private slots:
    void pingLoopback();
    void pingRejectsInvalidAddress();
    void adapterFactsHasIpv4();
    void interfaceTrafficIsMonotonic();
    void systemDnsResolvesLocalhost();
    void coreServicesAreRunning();
};

void TestDiagnosisProbe::pingLoopback()
{
    const PingResult result = DiagnosisProbe::ping(QStringLiteral("127.0.0.1"), 3, 500);
    QVERIFY2(result.ok, qPrintable(result.error));
    QCOMPARE(result.sent, 3);
    QCOMPARE(result.received, 3);
    QCOMPARE(result.lossPercent, 0.0);
}

void TestDiagnosisProbe::pingRejectsInvalidAddress()
{
    const PingResult result = DiagnosisProbe::ping(QStringLiteral("999.1.1.1"), 1, 200);
    QVERIFY(!result.ok);
    QVERIFY(!result.error.isEmpty());
}

void TestDiagnosisProbe::adapterFactsHasIpv4()
{
    const AdapterFacts facts = DiagnosisProbe::adapterFacts();
    QVERIFY(facts.anyUp);
    QVERIFY(!facts.ipv4.isEmpty());
    // 网关不能是 0.0.0.0 / 回环：那说明选错了网卡（虚拟网卡或未取到默认路由）。
    QVERIFY(facts.gateway.isEmpty() || (!facts.gateway.startsWith(QStringLiteral("0.")) && !facts.gateway.startsWith(QStringLiteral("127."))));
}

void TestDiagnosisProbe::interfaceTrafficIsMonotonic()
{
    const TrafficSample first = DiagnosisProbe::interfaceTraffic();
    QVERIFY(first.ok);
    QThread::msleep(200);
    const TrafficSample second = DiagnosisProbe::interfaceTraffic();
    QVERIFY(second.ok);
    QVERIFY(second.rxBytes >= first.rxBytes);
    QVERIFY(second.txBytes >= first.txBytes);
}

void TestDiagnosisProbe::systemDnsResolvesLocalhost()
{
    const DnsResult result = DiagnosisProbe::resolveSystem(QStringLiteral("localhost"));
    QVERIFY(result.ok);
    QVERIFY(result.addresses.contains(QStringLiteral("127.0.0.1")));
}

void TestDiagnosisProbe::coreServicesAreRunning()
{
    const QVector<ServiceState> states = DiagnosisProbe::queryServices({QStringLiteral("Dnscache")});
    QCOMPARE(states.size(), 1);
    QVERIFY(states.first().running);
}


QTEST_MAIN(TestDiagnosisProbe)
#include "tst_diagnosis_probe.moc"
