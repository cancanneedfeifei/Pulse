#include <QtTest>

#include "platform/win/PowerProvider.h"

class TestPowerProvider : public QObject
{
    Q_OBJECT

private slots:
    void samplesBattery();
    void acPowerHasNoRemainingTime();
    void computesHealthFromIoctl();
    void doubleInitializeIsSafe();
};

void TestPowerProvider::samplesBattery()
{
    pulse::platform::PowerProvider provider;
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));
    QCOMPARE(provider.name(), QStringLiteral("battery-ioctl"));

    pulse::core::PowerInfo power;
    provider.sample(power);

    qInfo() << "batteries:" << power.batteryCount
            << "present:" << power.isBatteryPresent
            << "ac:" << power.isOnAcPower
            << "percent:" << power.batteryPercent.value.value_or(-1.0)
            << "state:" << static_cast<int>(power.chargeState);

    if (power.batteryCount == 0) {
        QSKIP("本机无电池设备");
    }
    QVERIFY(power.isBatteryPresent);
    QVERIFY(power.batteryPercent.value.has_value());
    QVERIFY(*power.batteryPercent.value >= 0.0);
    QVERIFY(*power.batteryPercent.value <= 100.0);
}

void TestPowerProvider::acPowerHasNoRemainingTime()
{
    pulse::platform::PowerProvider provider;
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));

    pulse::core::PowerInfo power;
    provider.sample(power);
    if (power.batteryCount == 0) {
        QSKIP("本机无电池设备");
    }

    if (power.isOnAcPower) {
        // AC 供电：剩余时间属于"不适用"，必须是 Unavailable 且带原因，不能是 0
        QVERIFY(!power.secondsRemaining.value.has_value());
        QVERIFY2(power.secondsRemaining.detail.contains(QStringLiteral("AC")),
                 "AC 状态应写在 detail 中");
    } else {
        QSKIP("本机当前使用电池供电");
    }
}

void TestPowerProvider::computesHealthFromIoctl()
{
    pulse::platform::PowerProvider provider;
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));

    pulse::core::PowerInfo power;
    provider.sample(power);
    if (power.batteryCount == 0) {
        QSKIP("本机无电池设备");
    }

    qInfo() << "designed:" << power.designedCapacityMWh.value.value_or(0)
            << "full:" << power.fullChargedCapacityMWh.value.value_or(0)
            << "cycles:" << power.cycleCount.value.value_or(0)
            << "health:" << power.batteryHealthPercent.value.value_or(-1.0)
            << "voltage:" << power.voltageV.value.value_or(-1.0);

    if (!power.batteryHealthPercent.value.has_value()) {
        QSKIP("本机电池未提供容量数据");
    }
    QVERIFY(power.designedCapacityMWh.value.has_value());
    QVERIFY(power.fullChargedCapacityMWh.value.has_value());
    QVERIFY(*power.designedCapacityMWh.value > 0);
    QVERIFY(*power.fullChargedCapacityMWh.value > 0);

    // 本机探测值约 96.14%，允许电池状态变化但必须落在合理范围
    QVERIFY2(*power.batteryHealthPercent.value > 50.0 && *power.batteryHealthPercent.value <= 120.0,
             qPrintable(QStringLiteral("健康度异常: %1").arg(*power.batteryHealthPercent.value)));
}

void TestPowerProvider::doubleInitializeIsSafe()
{
    // D3：重复初始化必须先释放旧句柄，且行为保持一致（不崩溃、计数稳定）
    pulse::platform::PowerProvider provider;
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));

    pulse::core::PowerInfo first;
    provider.sample(first);

    QVERIFY2(provider.initialize(&error), qPrintable(error));   // 第二次初始化

    pulse::core::PowerInfo second;
    provider.sample(second);

    QCOMPARE(second.batteryCount, first.batteryCount);
}

QTEST_MAIN(TestPowerProvider)
#include "tst_power_provider.moc"