#include <QtTest>

#include "core/format/UnitFormat.h"

class TestFormat : public QObject
{
    Q_OBJECT

private slots:
    void formatsBytes();
    void formatsRates();
    void splitsRatesForWidgets();
    void splitsMegabytesPerSecond();
    void splitsBytesForWidgets();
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

void TestFormat::splitsRatesForWidgets()
{
    // 小流量保持 B/s 精度，不会被四舍五入成 0.0 MB/s
    const auto tiny = pulse::core::splitRate(336.0);
    QCOMPARE(tiny.unit, QStringLiteral("B/s"));
    QCOMPARE(tiny.value, 336.0);
    QCOMPARE(tiny.decimals, 0);

    const auto kilo = pulse::core::splitRate(2.0 * 1024.0);
    QCOMPARE(kilo.unit, QStringLiteral("KB/s"));
    QCOMPARE(kilo.value, 2.0);
    QCOMPARE(kilo.decimals, 1);

    const auto bytes = pulse::core::splitRate(120.0);
    QCOMPARE(bytes.unit, QStringLiteral("B/s"));
    QCOMPARE(bytes.decimals, 0);

    const auto mega = pulse::core::splitRate(5.0 * 1024.0 * 1024.0);
    QCOMPARE(mega.unit, QStringLiteral("MB/s"));
    QCOMPARE(mega.value, 5.0);
}

void TestFormat::splitsMegabytesPerSecond()
{
    // 测速结果固定用 MB/s，不自动升降单位
    const auto small = pulse::core::splitMegabytesPerSecond(512.0 * 1024.0);
    QCOMPARE(small.unit, QStringLiteral("MB/s"));
    QCOMPARE(small.decimals, 2);
    QCOMPARE(small.value, 0.5);

    const auto fast = pulse::core::splitMegabytesPerSecond(12.5 * 1024.0 * 1024.0);
    QCOMPARE(fast.unit, QStringLiteral("MB/s"));
    QCOMPARE(fast.value, 12.5);
}

void TestFormat::splitsBytesForWidgets()
{
    const auto small = pulse::core::splitBytes(900);
    QCOMPARE(small.unit, QStringLiteral("B"));
    QCOMPARE(small.decimals, 0);

    const auto kilo = pulse::core::splitBytes(2048);
    QCOMPARE(kilo.unit, QStringLiteral("KB"));
    QCOMPARE(kilo.value, 2.0);

    const auto giga = pulse::core::splitBytes(3ull * 1024ull * 1024ull * 1024ull);
    QCOMPARE(giga.unit, QStringLiteral("GB"));
    QCOMPARE(giga.value, 3.0);
}

QTEST_MAIN(TestFormat)
#include "tst_format.moc"