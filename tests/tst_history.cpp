#include <QtTest>

#include "core/model/HistorySnapshot.h"
#include "core/model/SystemSnapshot.h"
#include "core/store/SnapshotStore.h"

namespace {

pulse::core::GpuInfo makeGpu(const QString &name, quint16 vendorId, quint16 deviceId,
                             double usage, double temperature)
{
    pulse::core::GpuInfo gpu;
    gpu.name = name;
    gpu.vendorId = vendorId;
    gpu.deviceId = deviceId;
    gpu.usagePercent = pulse::core::Metric<double>::available(usage);
    gpu.temperatureC = pulse::core::Metric<double>::available(temperature);
    return gpu;
}

pulse::core::SystemSnapshot makeSnapshot(qint64 timestampMs, double cpuUsage, double memoryUsage)
{
    pulse::core::SystemSnapshot snapshot;
    snapshot.timestampMs = timestampMs;
    snapshot.cpu.usagePercent = pulse::core::Metric<double>::available(cpuUsage);
    snapshot.memory.usagePercent = pulse::core::Metric<double>::available(memoryUsage);
    return snapshot;
}

} // namespace

class TestHistory : public QObject
{
    Q_OBJECT

private slots:
    void windowKeepsOnlyRecentPoints();
    void windowRejectsInvalidSpan();
    void cpuHistoryCarriesTimestamps();
    void missingValuesRemainNullopt();
    void gpuHistoryFiltersByDeviceKey();
    void historySnapshotExposesGpuEntries();
    void diskSeriesAggregateAllDisks();
    void diskHistoryIsPerDisk();
    void networkSeriesAggregateAdapters();

};

void TestHistory::windowKeepsOnlyRecentPoints()
{
    pulse::core::HistorySeries series;
    for (qint64 t = 0; t <= 5000; t += 1000) {
        series.timestampsMs.push_back(t);
        series.values.push_back(static_cast<double>(t / 1000));
    }

    const auto window = series.window(5000, 2000);
    QCOMPARE(window.size(), std::size_t(3));   // 3000, 4000, 5000
    QCOMPARE(window.timestampsMs.front(), qint64(3000));
    QCOMPARE(window.timestampsMs.back(), qint64(5000));
    QCOMPARE(*window.values.back(), 5.0);
}

void TestHistory::windowRejectsInvalidSpan()
{
    pulse::core::HistorySeries series;
    series.timestampsMs.push_back(1000);
    series.values.push_back(1.0);

    QVERIFY(series.window(1000, 0).isEmpty());
    QVERIFY(series.window(1000, -5).isEmpty());
}

void TestHistory::cpuHistoryCarriesTimestamps()
{
    pulse::core::SnapshotStore store(10);
    store.append(makeSnapshot(1000, 10.0, 40.0));
    store.append(makeSnapshot(2000, 20.0, 45.0));

    const auto cpu = store.cpuUsageHistory();
    QCOMPARE(cpu.size(), std::size_t(2));
    QCOMPARE(cpu.timestampsMs.at(0), qint64(1000));
    QCOMPARE(cpu.timestampsMs.at(1), qint64(2000));
    QCOMPARE(*cpu.values.at(1), 20.0);

    const auto memory = store.memoryUsageHistory();
    QCOMPARE(*memory.values.at(0), 40.0);
}

void TestHistory::missingValuesRemainNullopt()
{
    pulse::core::SnapshotStore store(10);
    auto first = makeSnapshot(1000, 10.0, 40.0);
    pulse::core::SystemSnapshot second;
    second.timestampMs = 2000;   // 未设置 usage → 空值
    store.append(first);
    store.append(second);

    const auto cpu = store.cpuUsageHistory();
    QVERIFY(cpu.values.at(0).has_value());
    QVERIFY2(!cpu.values.at(1).has_value(), "缺失帧必须保持 nullopt，不能填 0");
}

void TestHistory::gpuHistoryFiltersByDeviceKey()
{
    pulse::core::SnapshotStore store(10);

    auto first = makeSnapshot(1000, 5.0, 40.0);
    first.gpus.push_back(makeGpu(QStringLiteral("NVIDIA GeForce RTX 3050"), 0x10DE, 0x25A2, 10.0, 60.0));
    first.gpus.push_back(makeGpu(QStringLiteral("Intel(R) UHD Graphics"), 0x8086, 0x9A68, 2.0, 45.0));

    auto second = makeSnapshot(2000, 6.0, 41.0);
    second.gpus.push_back(makeGpu(QStringLiteral("NVIDIA GeForce RTX 3050"), 0x10DE, 0x25A2, 20.0, 61.0));
    second.gpus.push_back(makeGpu(QStringLiteral("Intel(R) UHD Graphics"), 0x8086, 0x9A68, 3.0, 46.0));

    store.append(first);
    store.append(second);

    const QString nvidiaKey = pulse::core::gpuDeviceKey(first.gpus.at(0));
    const QString intelKey = pulse::core::gpuDeviceKey(first.gpus.at(1));

    const auto nvidiaUsage = store.gpuUsageHistory(nvidiaKey);
    const auto intelUsage = store.gpuUsageHistory(intelKey);
    QCOMPARE(*nvidiaUsage.values.at(1), 20.0);
    QCOMPARE(*intelUsage.values.at(1), 3.0);


}

void TestHistory::historySnapshotExposesGpuEntries()
{
    pulse::core::SnapshotStore store(10);
    auto snapshot = makeSnapshot(1000, 5.0, 40.0);
    snapshot.gpus.push_back(makeGpu(QStringLiteral("GPU A"), 0x10DE, 0x25A2, 10.0, 60.0));
    store.append(snapshot);

    const auto history = store.historySnapshot();
    QCOMPARE(history.gpus.size(), std::size_t(1));

    const QString key = pulse::core::gpuDeviceKey(snapshot.gpus.front());
    QVERIFY(history.gpu(key) != nullptr);
    QVERIFY2(history.gpu(QStringLiteral("unknown")) == nullptr, "未知设备必须返回空");
}

void TestHistory::diskSeriesAggregateAllDisks()
{
    pulse::core::SnapshotStore store(10);
    auto snapshot = makeSnapshot(1000, 5.0, 40.0);

    pulse::core::PhysicalDiskInfo a;
    a.index = 0;
    a.readBytesPerSec = pulse::core::Metric<double>::available(1024.0);
    a.writeBytesPerSec = pulse::core::Metric<double>::available(512.0);
    pulse::core::PhysicalDiskInfo b;
    b.index = 1;
    b.readBytesPerSec = pulse::core::Metric<double>::available(2048.0);
    b.writeBytesPerSec = pulse::core::Metric<double>::available(256.0);
    snapshot.physicalDisks = {a, b};
    store.append(snapshot);

    QCOMPARE(*store.diskReadHistory().values.front(), 3072.0);
    QCOMPARE(*store.diskWriteHistory().values.front(), 768.0);
}

void TestHistory::diskHistoryIsPerDisk()
{
    pulse::core::SnapshotStore store(10);

    pulse::core::PhysicalDiskInfo disk0;
    disk0.index = 0;
    disk0.readBytesPerSec = pulse::core::Metric<double>::available(1024.0);
    disk0.writeBytesPerSec = pulse::core::Metric<double>::available(512.0);

    pulse::core::PhysicalDiskInfo disk1;
    disk1.index = 1;
    disk1.readBytesPerSec = pulse::core::Metric<double>::available(2048.0);
    disk1.writeBytesPerSec = pulse::core::Metric<double>::available(256.0);

    auto first = makeSnapshot(1000, 5.0, 40.0);
    first.physicalDisks = {disk0, disk1};
    store.append(first);

    pulse::core::PhysicalDiskInfo disk0Later;
    disk0Later.index = 0;
    disk0Later.readBytesPerSec = pulse::core::Metric<double>::available(4096.0);
    disk0Later.writeBytesPerSec = pulse::core::Metric<double>::available(1024.0);
    auto second = makeSnapshot(2000, 6.0, 41.0);
    second.physicalDisks = {disk0Later};   // 1 号盘这一帧没采到
    store.append(second);

    const auto history = store.historySnapshot();
    QCOMPARE(history.disks.size(), std::size_t(1));

    const auto *entry = history.disk(0);
    QVERIFY(entry != nullptr);
    QCOMPARE(*entry->read.values.at(1), 4096.0);
    QCOMPARE(*entry->write.values.at(1), 1024.0);

    QVERIFY2(history.disk(1) == nullptr, "不再出现的磁盘不进入历史条目");

    // 逐盘序列必须按盘取值，不能是全网关合计
    QCOMPARE(*entry->read.values.at(0), 1024.0);
    QCOMPARE(*store.diskReadHistory(0).values.at(0), 1024.0);
    QCOMPARE(*store.diskReadHistory(1).values.at(0), 2048.0);
    QVERIFY2(!store.diskReadHistory(1).values.at(1).has_value(),
             "该帧缺盘的采样必须保持 nullopt，不能填 0");
}

void TestHistory::networkSeriesAggregateAdapters()
{
    pulse::core::SnapshotStore store(10);
    auto snapshot = makeSnapshot(1000, 5.0, 40.0);

    pulse::core::NetworkInfo wifi;
    wifi.name = QStringLiteral("WLAN");
    wifi.rxBytesPerSec = pulse::core::Metric<double>::available(100.0);
    wifi.txBytesPerSec = pulse::core::Metric<double>::available(50.0);
    pulse::core::NetworkInfo eth;
    eth.name = QStringLiteral("Ethernet");
    eth.rxBytesPerSec = pulse::core::Metric<double>::available(200.0);
    eth.txBytesPerSec = pulse::core::Metric<double>::available(25.0);
    snapshot.network = {wifi, eth};
    store.append(snapshot);

    QCOMPARE(*store.networkRxHistory().values.front(), 300.0);
    QCOMPARE(*store.networkTxHistory().values.front(), 75.0);
}


QTEST_MAIN(TestHistory)
#include "tst_history.moc"