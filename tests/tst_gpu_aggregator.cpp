#include <QtTest>

#include <vector>

#include "platform/win/GpuEngineAggregator.h"

namespace {

pulse::platform::GpuEngineSample makeSample(quint32 pid,
                                            const QString &engineType,
                                            double utilization,
                                            quint32 luidLow = 0x0001775b,
                                            quint32 luidHigh = 0)
{
    pulse::platform::GpuEngineSample sample;
    sample.pid = pid;
    sample.luidLow = luidLow;
    sample.luidHigh = luidHigh;
    sample.engineType = engineType;
    sample.utilization = utilization;
    return sample;
}

} // namespace

class TestGpuAggregator : public QObject
{
    Q_OBJECT

private slots:
    void parsesRealInstanceName();
    void rejectsMalformedInstanceNames();
    void sumsSameEngineTypeAcrossProcesses();
    void takesMaxAcrossEngineTypesInsteadOfSumming();
    void clampsToHundred();
    void returnsNulloptWhenLuidHasNoSamples();
    void ignoresOtherLuid();
};

void TestGpuAggregator::parsesRealInstanceName()
{
    pulse::platform::GpuEngineSample sample;
    const QString name = QStringLiteral(
        "pid_1234_luid_0x00000000_0x0001775b_phys_0_eng_0_engtype_3D");
    QVERIFY(pulse::platform::parseGpuEngineInstance(name, &sample));
    QCOMPARE(sample.pid, quint32(1234));
    QCOMPARE(sample.luidHigh, quint32(0));
    QCOMPARE(sample.luidLow, quint32(0x0001775b));
    QCOMPARE(sample.phys, quint32(0));
    QCOMPARE(sample.engineIndex, 0);
    QCOMPARE(sample.engineType, QStringLiteral("3D"));
}

void TestGpuAggregator::rejectsMalformedInstanceNames()
{
    pulse::platform::GpuEngineSample sample;
    QVERIFY(!pulse::platform::parseGpuEngineInstance(QStringLiteral(""), &sample));
    QVERIFY(!pulse::platform::parseGpuEngineInstance(QStringLiteral("garbage"), &sample));
    QVERIFY(!pulse::platform::parseGpuEngineInstance(
        QStringLiteral("pid_1_luid_0x0_0x0_phys_0_eng_0_engtype_3D"), &sample));
}

void TestGpuAggregator::sumsSameEngineTypeAcrossProcesses()
{
    const std::vector<pulse::platform::GpuEngineSample> samples{
        makeSample(100, QStringLiteral("3D"), 30.0),
        makeSample(200, QStringLiteral("3D"), 20.0),
    };
    const auto usage = pulse::platform::aggregateGpuUsage(samples, 0x0001775b, 0);
    QVERIFY(usage.has_value());
    QCOMPARE(*usage, 50.0);
}

void TestGpuAggregator::takesMaxAcrossEngineTypesInsteadOfSumming()
{
    // 3D 与 Copy 可以同时跑满：相加会得到 120%，这是错误的聚合方式
    const std::vector<pulse::platform::GpuEngineSample> samples{
        makeSample(100, QStringLiteral("3D"), 60.0),
        makeSample(100, QStringLiteral("Copy"), 60.0),
    };
    const auto usage = pulse::platform::aggregateGpuUsage(samples, 0x0001775b, 0);
    QVERIFY(usage.has_value());
    QCOMPARE(*usage, 60.0);
}

void TestGpuAggregator::clampsToHundred()
{
    const std::vector<pulse::platform::GpuEngineSample> samples{
        makeSample(100, QStringLiteral("3D"), 80.0),
        makeSample(200, QStringLiteral("3D"), 80.0),
    };
    const auto usage = pulse::platform::aggregateGpuUsage(samples, 0x0001775b, 0);
    QVERIFY(usage.has_value());
    QCOMPARE(*usage, 100.0);
}

void TestGpuAggregator::returnsNulloptWhenLuidHasNoSamples()
{
    QVERIFY(!pulse::platform::aggregateGpuUsage({}, 0x0001775b, 0).has_value());
}

void TestGpuAggregator::ignoresOtherLuid()
{
    const std::vector<pulse::platform::GpuEngineSample> samples{
        makeSample(100, QStringLiteral("3D"), 40.0, 0x00012067),
    };
    QVERIFY(!pulse::platform::aggregateGpuUsage(samples, 0x0001775b, 0).has_value());
    const auto other = pulse::platform::aggregateGpuUsage(samples, 0x00012067, 0);
    QVERIFY(other.has_value());
    QCOMPARE(*other, 40.0);
}

QTEST_MAIN(TestGpuAggregator)
#include "tst_gpu_aggregator.moc"