#include <QtTest>

#include "core/alerts/AlertEngine.h"
#include "core/model/SystemSnapshot.h"

namespace {

pulse::core::SystemSnapshot baseSnapshot()
{
    pulse::core::SystemSnapshot snapshot;
    snapshot.timestampMs = 1000;
    snapshot.connectivity.checkedAtMs = 1000;
    snapshot.connectivity.hasDefaultRoute = true;
    return snapshot;
}

pulse::core::AlertEngine::Config defaultConfig()
{
    pulse::core::AlertEngine::Config config;
    config.temperatureEnabled = true;
    config.temperatureThresholdC = 85.0;
    config.temperatureCooldownSeconds = 60;
    config.networkEnabled = true;
    config.diskEnabled = true;
    config.cpuSustainedEnabled = true;
    return config;
}

} // namespace

class TestAlertEngine : public QObject
{
    Q_OBJECT

private slots:
    void temperatureStillWorksThroughEngine();
    void networkOutageFiresOncePerEdge();
    void networkStaleProbeIsIgnored();
    void networkProxyUnreachableIsReported();
    void diskBelowThresholdFiresWithCooldown();
    void diskAboveThresholdStaysQuiet();
    void cpuSustainedFiresAfterWindow();
    void cpuSpikeDoesNotFire();
};

void TestAlertEngine::temperatureStillWorksThroughEngine()
{
    pulse::core::AlertEngine engine;
    engine.configure(defaultConfig());

    auto snapshot = baseSnapshot();
    snapshot.cpu.temperatureC = pulse::core::Metric<double>::available(95.0);

    const auto events = engine.check(snapshot, 1000);
    QCOMPARE(events.size(), std::size_t(1));
    QVERIFY(events.front().title.contains(QStringLiteral("CPU")));
}

void TestAlertEngine::networkOutageFiresOncePerEdge()
{
    pulse::core::AlertEngine engine;
    engine.configure(defaultConfig());

    auto snapshot = baseSnapshot();
    snapshot.connectivity.hasDefaultRoute = false;

    // 第一次进入异常：最多少一条告警
    const auto first = engine.check(snapshot, 1000);
    QCOMPARE(first.size(), std::size_t(1));

    // 持续异常：不重复弹
    snapshot.timestampMs = 2000;
    snapshot.connectivity.checkedAtMs = 2000;
    QVERIFY(engine.check(snapshot, 2000).empty());

    // 恢复正常后再次断开（跨越冷却时间）：重新告警
    auto healthy = baseSnapshot();
    healthy.connectivity.checkedAtMs = 3000;
    QVERIFY(engine.check(healthy, 3000).empty());

    auto broken = baseSnapshot();
    broken.connectivity.hasDefaultRoute = false;
    broken.connectivity.checkedAtMs = 400000;
    const auto again = engine.check(broken, 400000);
    QCOMPARE(again.size(), std::size_t(1));
}

void TestAlertEngine::networkStaleProbeIsIgnored()
{
    pulse::core::AlertEngine engine;
    engine.configure(defaultConfig());

    auto snapshot = baseSnapshot();
    snapshot.connectivity.checkedAtMs = 0;   // 还没探测过
    snapshot.connectivity.hasDefaultRoute = false;
    QVERIFY(engine.check(snapshot, 1000).empty());

    // 探测结果太旧也不下结论
    snapshot.connectivity.checkedAtMs = 1000;
    QVERIFY(engine.check(snapshot, 10 * 60 * 1000).empty());
}

void TestAlertEngine::networkProxyUnreachableIsReported()
{
    pulse::core::AlertEngine engine;
    engine.configure(defaultConfig());

    auto snapshot = baseSnapshot();
    snapshot.connectivity.proxyMode = pulse::core::ProxyMode::Manual;
    snapshot.connectivity.proxyServer = QStringLiteral("127.0.0.1:7897");
    snapshot.connectivity.proxyReachable = false;

    const auto events = engine.check(snapshot, 1000);
    QCOMPARE(events.size(), std::size_t(1));
    QVERIFY(events.front().body.contains(QStringLiteral("7897")));
}

void TestAlertEngine::diskBelowThresholdFiresWithCooldown()
{
    pulse::core::AlertEngine engine;
    engine.configure(defaultConfig());

    auto snapshot = baseSnapshot();
    pulse::core::VolumeInfo volume;
    volume.mountPoint = QStringLiteral("C:\\");
    volume.totalBytes = 100ull * 1024 * 1024 * 1024;
    volume.freeBytes = 5ull * 1024 * 1024 * 1024;   // 5%
    snapshot.volumes.push_back(volume);

    const auto first = engine.check(snapshot, 1000);
    QCOMPARE(first.size(), std::size_t(1));
    QVERIFY(first.front().body.contains(QStringLiteral("C:")));

    QVERIFY(engine.check(snapshot, 5000).empty());
}

void TestAlertEngine::diskAboveThresholdStaysQuiet()
{
    pulse::core::AlertEngine engine;
    engine.configure(defaultConfig());

    auto snapshot = baseSnapshot();
    pulse::core::VolumeInfo volume;
    volume.mountPoint = QStringLiteral("C:\\");
    volume.totalBytes = 100ull * 1024 * 1024 * 1024;
    volume.freeBytes = 40ull * 1024 * 1024 * 1024;
    snapshot.volumes.push_back(volume);

    QVERIFY(engine.check(snapshot, 1000).empty());
}

void TestAlertEngine::cpuSustainedFiresAfterWindow()
{
    pulse::core::AlertEngine engine;
    engine.configure(defaultConfig());

    bool fired = false;
    for (int second = 0; second <= 31; ++second) {
        auto snapshot = baseSnapshot();
        snapshot.cpu.usagePercent = pulse::core::Metric<double>::available(95.0);
        const qint64 now = static_cast<qint64>(second) * 1000;
        snapshot.timestampMs = now;
        if (!engine.check(snapshot, now).empty()) {
            fired = true;
        }
    }
    QVERIFY(fired);
}

void TestAlertEngine::cpuSpikeDoesNotFire()
{
    pulse::core::AlertEngine engine;
    engine.configure(defaultConfig());

    bool fired = false;
    for (int second = 0; second <= 31; ++second) {
        auto snapshot = baseSnapshot();
        // 每秒在 95% 与 40% 之间跳：不是"持续"高负载
        snapshot.cpu.usagePercent = pulse::core::Metric<double>::available(
            second % 2 == 0 ? 95.0 : 40.0);
        const qint64 now = static_cast<qint64>(second) * 1000;
        snapshot.timestampMs = now;
        if (!engine.check(snapshot, now).empty()) {
            fired = true;
        }
    }
    QVERIFY(!fired);
}

QTEST_MAIN(TestAlertEngine)
#include "tst_alert_engine.moc"
