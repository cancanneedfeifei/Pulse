#include <QtTest>

#include "platform/win/BatteryParsing.h"

using pulse::core::ChargeState;
using namespace pulse::platform;

class TestBatteryParsing : public QObject
{
    Q_OBJECT

private slots:
    void mapsPowerStateBits();
    void acPowerIsNotDischarging();
    void normalizesRateSign();
    void detectsUnknownRate();
    void computesHealth();
    void rejectsZeroCapacity();
    void keepsOverHundredPercent();
    void detectsRelativeCapacity();
};

void TestBatteryParsing::mapsPowerStateBits()
{
    QCOMPARE(chargeStateFromPowerState(0x00), ChargeState::Unknown);
    QCOMPARE(chargeStateFromPowerState(kPowerOnLine), ChargeState::NotCharging);
    QCOMPARE(chargeStateFromPowerState(kPowerOnLine | kPowerCharging), ChargeState::Charging);
    QCOMPARE(chargeStateFromPowerState(kPowerDischarging), ChargeState::Discharging);
    QCOMPARE(chargeStateFromPowerState(kPowerDischarging | kPowerCritical), ChargeState::Discharging);
    QCOMPARE(chargeStateFromPowerState(kPowerOnLine | kPowerCritical), ChargeState::NotCharging);
}

void TestBatteryParsing::acPowerIsNotDischarging()
{
    // 关键回归：0x01 只是 AC 可用，绝不能判成放电
    QVERIFY(isOnAcPower(kPowerOnLine));
    QVERIFY(!isOnAcPower(kPowerDischarging));
    QCOMPARE(chargeStateFromPowerState(kPowerOnLine), ChargeState::NotCharging);
}

void TestBatteryParsing::normalizesRateSign()
{
    // 驱动：充电为正(+1200)，放电为负(-800)
    QCOMPARE(normalizeRateMw(1200), -1200.0);   // 充电 → 本项目为负
    QCOMPARE(normalizeRateMw(-800), 800.0);     // 放电 → 本项目为正
    QCOMPARE(normalizeRateMw(0), 0.0);
}

void TestBatteryParsing::detectsUnknownRate()
{
    QVERIFY(isUnknownRate(kUnknownRate));
    QVERIFY(!isUnknownRate(0));
    QVERIFY(!isUnknownRate(-1));
}

void TestBatteryParsing::computesHealth()
{
    const auto health = healthPercent(40150, 38602);
    QVERIFY(health.has_value());
    QVERIFY(qAbs(*health - 96.14) < 0.01);
}

void TestBatteryParsing::rejectsZeroCapacity()
{
    QVERIFY(!healthPercent(0, 38602).has_value());
    QVERIFY(!healthPercent(40150, 0).has_value());
    QVERIFY(!healthPercent(0, 0).has_value());
}

void TestBatteryParsing::keepsOverHundredPercent()
{
    // 满充容量大于设计容量时保留原始结果，不做封顶/修正
    const auto health = healthPercent(1000, 1200);
    QVERIFY(health.has_value());
    QCOMPARE(*health, 120.0);
}

void TestBatteryParsing::detectsRelativeCapacity()
{
    QVERIFY(isRelativeCapacity(kCapacityRelative));
    QVERIFY(!isRelativeCapacity(0x80000000u));
    QVERIFY(!isRelativeCapacity(0));
}

QTEST_MAIN(TestBatteryParsing)
#include "tst_battery_parsing.moc"