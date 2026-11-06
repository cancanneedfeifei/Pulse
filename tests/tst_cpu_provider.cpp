#include <QtTest>

#include "core/model/SystemSnapshot.h"
#include "platform/win/CpuProvider.h"

class TestCpuProvider : public QObject
{
    Q_OBJECT

private slots:
    void initializeSucceeds();
    void samplesRealisticValues();
    void temperatureIsAcpiZoneOrUnavailable();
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

void TestCpuProvider::temperatureIsAcpiZoneOrUnavailable()
{
    pulse::platform::CpuProvider provider;
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));

    pulse::core::CpuInfo info;
    provider.sample(info);
    QTest::qWait(300);
    provider.sample(info);

    qInfo() << "temperature:" << info.temperatureC.value.value_or(-999.0)
            << "status:" << static_cast<int>(info.temperatureC.status)
            << "detail:" << info.temperatureC.detail;

    if (info.temperatureC.value.has_value()) {
        // 允许显示，但必须是 ACPI 热区语义、数值合理、且带来源说明
        QCOMPARE(info.temperatureC.status, pulse::core::DataStatus::Available);
        const double celsius = *info.temperatureC.value;
        QVERIFY(celsius >= -40.0);
        QVERIFY(celsius <= 150.0);
        QVERIFY2(info.temperatureC.detail.contains(QStringLiteral("ACPI")),
                 "可用的温度必须标注 ACPI thermal zone 来源");
        QVERIFY2(!info.temperatureC.detail.contains(QStringLiteral("Core"), Qt::CaseInsensitive),
                 "不得把 ACPI 热区标注成 CPU 核心温度");
        QVERIFY2(!info.temperatureC.detail.contains(QStringLiteral("Package"), Qt::CaseInsensitive),
                 "不得把 ACPI 热区标注成 CPU 封装温度");
    } else {
        // 取不到时必须是 Unavailable 且带原因，不允许无来源的数值
        QCOMPARE(info.temperatureC.status, pulse::core::DataStatus::Unavailable);
        QVERIFY(!info.temperatureC.detail.isEmpty());
    }
}

QTEST_MAIN(TestCpuProvider)
#include "tst_cpu_provider.moc"