#include <QtTest>

#include <vector>

#include "platform/win/StorageParsing.h"

namespace {

std::vector<unsigned char> makeSmartLog(quint8 criticalWarning, quint16 kelvin, quint8 used)
{
    std::vector<unsigned char> log(512, 0);
    log[0] = criticalWarning;
    log[1] = static_cast<unsigned char>(kelvin & 0xFF);
    log[2] = static_cast<unsigned char>((kelvin >> 8) & 0xFF);
    log[5] = used;
    return log;
}

} // namespace

class TestStorageParsing : public QObject
{
    Q_OBJECT

private slots:
    void parsesValidSmartLog();
    void rejectsShortOrNullBuffer();
    void convertsKelvinToCelsius();
    void rejectsOutOfRangeKelvin();
    void mapsCriticalWarningBits();
    void parsesPhysicalDiskInstanceNames();
};

void TestStorageParsing::parsesValidSmartLog()
{
    const auto log = makeSmartLog(0x00, 323, 5);
    const auto parsed = pulse::platform::parseNvmeSmartLog(log.data(), static_cast<int>(log.size()));

    QVERIFY(parsed.isValid);
    QCOMPARE(parsed.criticalWarning, quint8(0x00));
    QCOMPARE(parsed.compositeKelvin, quint16(323));
    QCOMPARE(parsed.percentageUsed, quint8(5));

    const auto celsius = pulse::platform::celsiusFromKelvin(parsed.compositeKelvin);
    QVERIFY(celsius.has_value());
    QVERIFY(qAbs(*celsius - 49.85) < 0.01);
}

void TestStorageParsing::rejectsShortOrNullBuffer()
{
    const auto log = makeSmartLog(0, 300, 0);

    QVERIFY(!pulse::platform::parseNvmeSmartLog(nullptr, 512).isValid);
    QVERIFY(!pulse::platform::parseNvmeSmartLog(log.data(), 511).isValid);
    QVERIFY(!pulse::platform::parseNvmeSmartLog(log.data(), 0).isValid);
}

void TestStorageParsing::convertsKelvinToCelsius()
{
    const auto freezing = pulse::platform::celsiusFromKelvin(273);
    QVERIFY(freezing.has_value());
    QVERIFY(qAbs(*freezing - (-0.15)) < 0.01);

    const auto hot = pulse::platform::celsiusFromKelvin(423);
    QVERIFY(hot.has_value());
    QVERIFY(qAbs(*hot - 149.85) < 0.01);
}

void TestStorageParsing::rejectsOutOfRangeKelvin()
{
    QVERIFY(!pulse::platform::celsiusFromKelvin(0).has_value());
    QVERIFY(!pulse::platform::celsiusFromKelvin(250).has_value());
    QVERIFY(!pulse::platform::celsiusFromKelvin(424).has_value());
    QVERIFY(!pulse::platform::celsiusFromKelvin(65535).has_value());
}

void TestStorageParsing::mapsCriticalWarningBits()
{
    using pulse::core::HealthState;
    using pulse::platform::healthStateFromCriticalWarning;

    QCOMPARE(healthStateFromCriticalWarning(0x00), HealthState::Good);

    // bit 0（备用块不足）、bit 1（温度告警）→ Warning
    QCOMPARE(healthStateFromCriticalWarning(0x01), HealthState::Warning);
    QCOMPARE(healthStateFromCriticalWarning(0x02), HealthState::Warning);
    QCOMPARE(healthStateFromCriticalWarning(0x03), HealthState::Warning);

    // bit 2..5（可靠性下降 / 只读 / 备份失败 / 持久内存只读）→ Critical
    QCOMPARE(healthStateFromCriticalWarning(0x04), HealthState::Critical);
    QCOMPARE(healthStateFromCriticalWarning(0x08), HealthState::Critical);
    QCOMPARE(healthStateFromCriticalWarning(0x10), HealthState::Critical);
    QCOMPARE(healthStateFromCriticalWarning(0x20), HealthState::Critical);

    // 多位混合取最严重
    QCOMPARE(healthStateFromCriticalWarning(0x05), HealthState::Critical);
    QCOMPARE(healthStateFromCriticalWarning(0x22), HealthState::Critical);

    // 仅保留位（6..7）被置位：不当作 Good
    QCOMPARE(healthStateFromCriticalWarning(0x40), HealthState::Warning);
    QCOMPARE(healthStateFromCriticalWarning(0x80), HealthState::Warning);
}

void TestStorageParsing::parsesPhysicalDiskInstanceNames()
{
    using pulse::platform::diskIndexFromPhysicalDiskInstance;

    QCOMPARE(diskIndexFromPhysicalDiskInstance(QStringLiteral("0 d:")), std::optional<int>(0));
    QCOMPARE(diskIndexFromPhysicalDiskInstance(QStringLiteral("1 c:")), std::optional<int>(1));
    QCOMPARE(diskIndexFromPhysicalDiskInstance(QStringLiteral("2 ")), std::optional<int>(2));
    QCOMPARE(diskIndexFromPhysicalDiskInstance(QStringLiteral("10 e:")), std::optional<int>(10));

    QVERIFY(!diskIndexFromPhysicalDiskInstance(QStringLiteral("_total")).has_value());
    QVERIFY(!diskIndexFromPhysicalDiskInstance(QString()).has_value());
    QVERIFY(!diskIndexFromPhysicalDiskInstance(QStringLiteral("abc")).has_value());
    QVERIFY(!diskIndexFromPhysicalDiskInstance(QStringLiteral("-1 x:")).has_value());
}

QTEST_MAIN(TestStorageParsing)
#include "tst_storage_parsing.moc"
