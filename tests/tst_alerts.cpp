#include <QtTest>

#include "core/alerts/TemperatureAlert.h"
#include "core/model/SystemSnapshot.h"

namespace {

pulse::core::SystemSnapshot snapshotWithTemperatures(double cpuC, double gpuC)
{
    pulse::core::SystemSnapshot snapshot;
    snapshot.timestampMs = 1000;
    if (cpuC > 0.0) {
        snapshot.cpu.temperatureC = pulse::core::Metric<double>::available(cpuC);
    }
    if (gpuC > 0.0) {
        pulse::core::GpuInfo gpu;
        gpu.name = QStringLiteral("NVIDIA GeForce RTX 3050");
        gpu.vendorId = 0x10DE;
        gpu.temperatureC = pulse::core::Metric<double>::available(gpuC);
        snapshot.gpus.push_back(gpu);
    }
    return snapshot;
}

} // namespace

class TestAlerts : public QObject
{
    Q_OBJECT

private slots:
    void disabledNeverFires();
    void belowThresholdStaysQuiet();
    void aboveThresholdFires();
    void cooldownSuppressesRepeat();
    void hottestSensorIsReported();
    void resetCooldownAllowsImmediateAlert();
    void missingDataStaysQuiet();
};

void TestAlerts::disabledNeverFires()
{
    pulse::core::TemperatureAlert alert;
    alert.configure(false, 60.0, 60);
    QVERIFY(!alert.check(snapshotWithTemperatures(95.0, 90.0), 1000).has_value());
}

void TestAlerts::belowThresholdStaysQuiet()
{
    pulse::core::TemperatureAlert alert;
    alert.configure(true, 85.0, 60);
    QVERIFY(!alert.check(snapshotWithTemperatures(60.0, 70.0), 1000).has_value());
}

void TestAlerts::aboveThresholdFires()
{
    pulse::core::TemperatureAlert alert;
    alert.configure(true, 85.0, 60);

    const auto event = alert.check(snapshotWithTemperatures(90.0, 70.0), 1000);
    QVERIFY2(event.has_value(), "超过阈值必须触发");
    QVERIFY2(event->title.contains(QStringLiteral("CPU")), qPrintable(event->title));
    QCOMPARE(event->temperatureC, 90.0);
    QCOMPARE(event->thresholdC, 85.0);
    QVERIFY(event->body.contains(QStringLiteral("90")));
}

void TestAlerts::cooldownSuppressesRepeat()
{
    pulse::core::TemperatureAlert alert;
    alert.configure(true, 85.0, 60);

    QVERIFY(alert.check(snapshotWithTemperatures(90.0, 0.0), 1000).has_value());
    QVERIFY2(!alert.check(snapshotWithTemperatures(91.0, 0.0), 20000).has_value(),
             "冷却期内不得重复弹窗");
    QVERIFY2(alert.check(snapshotWithTemperatures(92.0, 0.0), 62000).has_value(),
             "冷却结束后可再次提醒");
}

void TestAlerts::hottestSensorIsReported()
{
    pulse::core::TemperatureAlert alert;
    alert.configure(true, 80.0, 60);

    const auto event = alert.check(snapshotWithTemperatures(82.0, 96.0), 1000);
    QVERIFY(event.has_value());
    QVERIFY2(event->title.contains(QStringLiteral("NVIDIA")), qPrintable(event->title));
    QCOMPARE(event->temperatureC, 96.0);
}

void TestAlerts::resetCooldownAllowsImmediateAlert()
{
    pulse::core::TemperatureAlert alert;
    alert.configure(true, 85.0, 600);
    QVERIFY(alert.check(snapshotWithTemperatures(90.0, 0.0), 1000).has_value());
    alert.resetCooldown();
    QVERIFY(alert.check(snapshotWithTemperatures(90.0, 0.0), 2000).has_value());
}

void TestAlerts::missingDataStaysQuiet()
{
    pulse::core::TemperatureAlert alert;
    alert.configure(true, 85.0, 60);
    QVERIFY(!alert.check(pulse::core::SystemSnapshot{}, 1000).has_value());
}

QTEST_MAIN(TestAlerts)
#include "tst_alerts.moc"
