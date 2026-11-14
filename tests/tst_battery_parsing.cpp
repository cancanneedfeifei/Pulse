#include <QtTest>

#include <QDateTime>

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
    void throttleWindowSuppressesQuery();
    void firstFailureIsUnavailable();
    void failureAfterSuccessKeepsValueAsStale();
    void failureWithinIntervalDoesNotRetry();
    void retriesAfterInterval();
    void staleAgeUsesLastSuccess();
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

void TestBatteryParsing::throttleWindowSuppressesQuery()
{
    BatteryInfoState state;
    QVERIFY(isInfoQueryDue(state, 1000, 30000));           // 首帧必须查询

    recordInfoSuccess(state, 40150, 38602, 0, 2000);
    QVERIFY(!isInfoQueryDue(state, 31000, 30000));          // 29 s：不查询
    QVERIFY(isInfoQueryDue(state, 32000, 30000));           // 30 s：到期

    // 到期前对外是 Stale，且值保留（本轮未执行查询）
    const auto outcome = infoOutcome(state, 31000, 30000, false);
    QCOMPARE(outcome.status, pulse::core::DataStatus::Stale);
    QVERIFY(outcome.detail.contains(QStringLiteral("Throttled")));
    QVERIFY(outcome.detail.contains(QStringLiteral("last sampled")));
}

void TestBatteryParsing::firstFailureIsUnavailable()
{
    BatteryInfoState state;
    recordInfoFailure(state, 5000, 5);

    QCOMPARE(state.hasValue, false);
    const auto outcome = infoOutcome(state, 6000, 30000, true);
    QCOMPARE(outcome.status, pulse::core::DataStatus::Unavailable);
    QVERIFY2(outcome.detail.contains(QStringLiteral("QueryFailed (5)")), "必须带 Win32 错误码");
}

void TestBatteryParsing::failureAfterSuccessKeepsValueAsStale()
{
    BatteryInfoState state;
    recordInfoSuccess(state, 40150, 38602, 7, 1000);
    recordInfoFailure(state, 31000, 31);

    QVERIFY(state.hasValue);                 // 旧值保留
    QCOMPARE(state.designedMWh, quint64(40150));
    QCOMPARE(state.lastSuccessMs, qint64(1000));   // 成功时间不被失败覆盖
    QCOMPARE(state.lastError, 31);

    const auto outcome = infoOutcome(state, 31000, 30000, true);
    QCOMPARE(outcome.status, pulse::core::DataStatus::Stale);
    QVERIFY2(outcome.detail.contains(QStringLiteral("QueryFailed (31)")), "失败必须区别于节流");
    QVERIFY(!outcome.detail.contains(QStringLiteral("Throttled")));
    QVERIFY(outcome.detail.contains(QStringLiteral("last sampled")));
}

void TestBatteryParsing::failureWithinIntervalDoesNotRetry()
{
    BatteryInfoState state;
    recordInfoSuccess(state, 40150, 38602, 0, 1000);
    recordInfoFailure(state, 31000, 5);

    QVERIFY(!isInfoQueryDue(state, 32000, 30000));   // 失败后 30 s 内不重试
    QVERIFY(!isInfoQueryDue(state, 60999, 30000));
}

void TestBatteryParsing::retriesAfterInterval()
{
    BatteryInfoState state;
    recordInfoSuccess(state, 40150, 38602, 0, 1000);
    recordInfoFailure(state, 31000, 5);

    QVERIFY(isInfoQueryDue(state, 61000, 30000));    // 超过 30 s 允许重新尝试

    recordInfoSuccess(state, 40150, 38602, 1, 61000);
    QCOMPARE(state.lastError, 0);
    QCOMPARE(infoOutcome(state, 61000, 30000, true).status, pulse::core::DataStatus::Available);
}

void TestBatteryParsing::staleAgeUsesLastSuccess()
{
    BatteryInfoState state;
    recordInfoSuccess(state, 40150, 38602, 0, 3600000);   // 01:00:00
    recordInfoFailure(state, 3610000, 5);

    // 时间文本必须来自 lastSuccess，而不是失败时间
    const auto outcome = infoOutcome(state, 3610000, 30000, true);
    const QString expected = QDateTime::fromMSecsSinceEpoch(3600000).toString(QStringLiteral("HH:mm:ss"));
    QVERIFY2(outcome.detail.contains(expected), qPrintable(outcome.detail));
}

QTEST_MAIN(TestBatteryParsing)
#include "tst_battery_parsing.moc"