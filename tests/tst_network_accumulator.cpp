#include <QtTest>

#include <set>

#include "platform/win/NetworkAccumulator.h"

using pulse::platform::NetworkAccumulator;

class TestNetworkAccumulator : public QObject
{
    Q_OBJECT

private slots:
    void firstSampleDoesNotAccumulate();
    void integratesRateOverTime();
    void longGapDropsSample();
    void negativeRateIgnored();
    void retainOnlyDropsMissingInterfaces();
};

void TestNetworkAccumulator::firstSampleDoesNotAccumulate()
{
    NetworkAccumulator accumulator;
    QVERIFY(!accumulator.update(1, 2000.0, 1000.0, 1000));
    QCOMPARE(accumulator.sessionRx(1), quint64(0));
    QCOMPARE(accumulator.sessionTx(1), quint64(0));
}

void TestNetworkAccumulator::integratesRateOverTime()
{
    NetworkAccumulator accumulator;
    accumulator.update(1, 1000.0, 500.0, 1000);

    QVERIFY(accumulator.update(1, 2000.0, 1000.0, 2000));
    QCOMPARE(accumulator.sessionRx(1), quint64(2000));
    QCOMPARE(accumulator.sessionTx(1), quint64(1000));

    QVERIFY(accumulator.update(1, 3000.0, 1000.0, 3000));
    QCOMPARE(accumulator.sessionRx(1), quint64(5000));
    QCOMPARE(accumulator.sessionTx(1), quint64(2000));
}

void TestNetworkAccumulator::longGapDropsSample()
{
    NetworkAccumulator accumulator;
    accumulator.update(1, 0.0, 0.0, 0);

    QVERIFY(!accumulator.update(1, 1e6, 1e6, 60000));
    QCOMPARE(accumulator.sessionRx(1), quint64(0));
    QCOMPARE(accumulator.sessionTx(1), quint64(0));
}

void TestNetworkAccumulator::negativeRateIgnored()
{
    NetworkAccumulator accumulator;
    accumulator.update(1, 0.0, 0.0, 0);
    QVERIFY(!accumulator.update(1, -5.0, 10.0, 1000));
    QCOMPARE(accumulator.sessionRx(1), quint64(0));
    QCOMPARE(accumulator.sessionTx(1), quint64(0));
}

void TestNetworkAccumulator::retainOnlyDropsMissingInterfaces()
{
    NetworkAccumulator accumulator;
    accumulator.update(1, 0.0, 0.0, 0);
    accumulator.update(2, 0.0, 0.0, 0);
    accumulator.update(1, 1000.0, 0.0, 1000);
    QCOMPARE(accumulator.sessionRx(1), quint64(1000));

    accumulator.retainOnly(std::set<quint32>{1});
    QCOMPARE(accumulator.sessionRx(1), quint64(1000));
    QCOMPARE(accumulator.sessionRx(2), quint64(0));
}

QTEST_MAIN(TestNetworkAccumulator)
#include "tst_network_accumulator.moc"