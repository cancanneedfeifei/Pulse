#include <QtTest>

#include "core/model/SystemSnapshot.h"
#include "platform/win/CpuProvider.h"

class TestCpuProvider : public QObject
{
    Q_OBJECT

private slots:
    void initializeSucceeds();
    void samplesRealisticValues();
    void temperatureIsAlwaysUnavailable();
};

void TestCpuProvider::initializeSucceeds()
{
    pulse::platform::CpuProvider provider;
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));
    QCOMPARE(provider.name(), QStringLiteral("pdh"));
}

void TestCpuProvider::samplesRealisticValues()
{
    pulse::platform::CpuProvider provider;
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));

    pulse::core::CpuInfo info;
    // 两次采样间隔 300ms，确保 PDH 比率计数器有有效窗口
    provider.sample(info);
    QTest::qWait(300);
    provider.sample(info);
    QTest::qWait(300);
    provider.sample(info);

    qInfo() << "model:" << info.modelName
            << "cores:" << info.physicalCores << "/" << info.logicalCores
            << "usage:" << info.usagePercent.value.value_or(-1.0)
            << info.usagePercent.detail
            << "clock:" << info.currentClockMHz.value.value_or(-1.0)
            << "perCore:" << info.perCoreUsagePercent.size();

    QVERIFY(!info.modelName.isEmpty());
    QVERIFY(info.logicalCores > 0);
    QVERIFY(info.physicalCores > 0);
    QVERIFY(info.physicalCores <= info.logicalCores);

    QVERIFY(info.usagePercent.value.has_value());
    const double usage = *info.usagePercent.value;
    QVERIFY(usage >= 0.0);
    QVERIFY(usage <= 100.0);

    if (info.currentClockMHz.value.has_value()) {
        QVERIFY(*info.currentClockMHz.value > 0.0);
    }
}

void TestCpuProvider::temperatureIsAlwaysUnavailable()
{
    pulse::platform::CpuProvider provider;
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));

    pulse::core::CpuInfo info;
    provider.sample(info);

    // Phase 2 没有可靠的通用温度来源：必须是 Unavailable，绝不填 0
    QVERIFY(!info.temperatureC.value.has_value());
    QCOMPARE(info.temperatureC.status, pulse::core::DataStatus::Unavailable);
    QVERIFY(!info.temperatureC.detail.isEmpty());
}

QTEST_MAIN(TestCpuProvider)
#include "tst_cpu_provider.moc"