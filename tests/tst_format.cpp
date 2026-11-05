#include <QtTest>

#include "core/format/UnitFormat.h"

class TestFormat : public QObject
{
    Q_OBJECT

private slots:
    void formatsBytes();
    void formatsRates();
    void formatsFrequency();
    void formatsPercent();
};

void TestFormat::formatsBytes()
{
    using pulse::core::formatBytes;
    QCOMPARE(formatBytes(0), QStringLiteral("0 B"));
    QCOMPARE(formatBytes(900), QStringLiteral("900 B"));
    QCOMPARE(formatBytes(1024), QStringLiteral("1.0 KB"));
    QCOMPARE(formatBytes(1536), QStringLiteral("1.5 KB"));
    QCOMPARE(formatBytes(13312ull * 1024 * 1024), QStringLiteral("13.0 GB"));
    QCOMPARE(formatBytes(2ull * 1024 * 1024 * 1024 * 1024), QStringLiteral("2.0 TB"));
}

void TestFormat::formatsRates()
{
    using pulse::core::formatRate;
    QCOMPARE(formatRate(0.0), QStringLiteral("0 B/s"));
    QCOMPARE(formatRate(512.0), QStringLiteral("512 B/s"));
    QCOMPARE(formatRate(128.4 * 1024 * 1024), QStringLiteral("128.4 MB/s"));
    QCOMPARE(formatRate(1024.0 * 1024 * 1024), QStringLiteral("1.0 GB/s"));
}

void TestFormat::formatsFrequency()
{
    using pulse::core::formatMhz;
    QCOMPARE(formatMhz(800.0), QStringLiteral("800 MHz"));
    QCOMPARE(formatMhz(3180.0), QStringLiteral("3.18 GHz"));
}

void TestFormat::formatsPercent()
{
    using pulse::core::formatPercent;
    QCOMPARE(formatPercent(38.4), QStringLiteral("38%"));
    QCOMPARE(formatPercent(38.44, 1), QStringLiteral("38.4%"));
}

QTEST_MAIN(TestFormat)
#include "tst_format.moc"