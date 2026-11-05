#include <QtTest>

#include "core/model/SystemSnapshot.h"
#include "core/format/UnitFormat.h"
#include "platform/win/MemoryProvider.h"

class TestMemoryProvider : public QObject
{
    Q_OBJECT

private slots:
    void initializeSucceeds();
    void samplesConsistentValues();
};

void TestMemoryProvider::initializeSucceeds()
{
    pulse::platform::MemoryProvider provider;
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));
    QCOMPARE(provider.name(), QStringLiteral("win32"));
}

void TestMemoryProvider::samplesConsistentValues()
{
    pulse::platform::MemoryProvider provider;
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));

    pulse::core::MemoryInfo info;
    provider.sample(info);

    qInfo() << "total:" << pulse::core::formatBytes(info.totalBytes)
            << "used:" << pulse::core::formatBytes(info.usedBytes.value.value_or(0))
            << "available:" << pulse::core::formatBytes(info.availableBytes.value.value_or(0))
            << "usage:" << info.usagePercent.value.value_or(-1.0);

    QVERIFY(info.totalBytes > 0);
    QVERIFY(info.usedBytes.value.has_value());
    QVERIFY(info.availableBytes.value.has_value());

    const quint64 used = *info.usedBytes.value;
    const quint64 available = *info.availableBytes.value;
    QVERIFY(used <= info.totalBytes);
    QVERIFY(available <= info.totalBytes);
    QVERIFY(used + available == info.totalBytes);

    QVERIFY(info.usagePercent.value.has_value());
    const double usage = *info.usagePercent.value;
    QVERIFY(usage >= 0.0);
    QVERIFY(usage <= 100.0);

    // Phase 2 未采集的字段必须是 N/A，不得填 0
    QVERIFY(!info.cachedBytes.value.has_value());
    QVERIFY(!info.committedBytes.value.has_value());
}

QTEST_MAIN(TestMemoryProvider)
#include "tst_memory_provider.moc"