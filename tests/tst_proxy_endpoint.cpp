#include <QtTest>

#include "core/net/ProxyEndpoint.h"

class TestProxyEndpoint : public QObject
{
    Q_OBJECT

private slots:
    void parsesPlainHostPort();
    void parsesSchemeList();
    void prefersHttpsEntry();
    void parsesIpv6();
    void rejectsInvalid();
};

void TestProxyEndpoint::parsesPlainHostPort()
{
    QString host;
    quint16 port = 0;
    QVERIFY(pulse::core::parseProxyEndpoint(QStringLiteral("127.0.0.1:7897"), &host, &port));
    QCOMPARE(host, QStringLiteral("127.0.0.1"));
    QCOMPARE(port, quint16(7897));
}

void TestProxyEndpoint::parsesSchemeList()
{
    QString host;
    quint16 port = 0;
    QVERIFY(pulse::core::parseProxyEndpoint(
        QStringLiteral("http=127.0.0.1:7890;https=127.0.0.1:7897"), &host, &port));
    QCOMPARE(host, QStringLiteral("127.0.0.1"));
    QCOMPARE(port, quint16(7897));
}

void TestProxyEndpoint::prefersHttpsEntry()
{
    QString host;
    quint16 port = 0;
    QVERIFY(pulse::core::parseProxyEndpoint(
        QStringLiteral("socks=127.0.0.1:1080;https=proxy.local:8443"), &host, &port));
    QCOMPARE(host, QStringLiteral("proxy.local"));
    QCOMPARE(port, quint16(8443));
}

void TestProxyEndpoint::parsesIpv6()
{
    QString host;
    quint16 port = 0;
    QVERIFY(pulse::core::parseProxyEndpoint(QStringLiteral("[::1]:7897"), &host, &port));
    QCOMPARE(host, QStringLiteral("::1"));
    QCOMPARE(port, quint16(7897));
}

void TestProxyEndpoint::rejectsInvalid()
{
    QString host;
    quint16 port = 0;
    QVERIFY(!pulse::core::parseProxyEndpoint(QString(), &host, &port));
    QVERIFY(!pulse::core::parseProxyEndpoint(QStringLiteral("127.0.0.1"), &host, &port));
    QVERIFY(!pulse::core::parseProxyEndpoint(QStringLiteral("127.0.0.1:0"), &host, &port));
    QVERIFY(!pulse::core::parseProxyEndpoint(QStringLiteral("127.0.0.1:99999"), &host, &port));
    QVERIFY(!pulse::core::parseProxyEndpoint(QStringLiteral(":8080"), &host, &port));
}

QTEST_MAIN(TestProxyEndpoint)
#include "tst_proxy_endpoint.moc"
