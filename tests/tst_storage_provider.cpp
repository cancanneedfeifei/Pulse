#include <QtTest>

#include <vector>

#include "core/model/SystemSnapshot.h"
#include "platform/win/StorageProvider.h"

namespace {

using pulse::core::DataStatus;
using pulse::core::HealthState;

} // namespace

class TestStorageProvider : public QObject
{
    Q_OBJECT

private slots:
    void initializesAndSamples();
    void readsNvmeTemperatureAndHealth();
    void temperatureBecomesStaleBetweenIntervals();
    void reportsSpeedsAfterPriming();
};

void TestStorageProvider::initializesAndSamples()
{
    pulse::platform::StorageProvider provider;
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));
    QCOMPARE(provider.name(), QStringLiteral("win32"));

    std::vector<pulse::core::PhysicalDiskInfo> disks;
    std::vector<pulse::core::VolumeInfo> volumes;
    provider.sample(disks, volumes);

    QVERIFY(!disks.empty());
    QVERIFY(!volumes.empty());

    for (const auto &disk : disks) {
        qInfo() << "disk" << disk.index << disk.model << disk.busType
                << static_cast<int>(disk.media) << disk.totalBytes << "bytes";
        QVERIFY(!disk.model.isEmpty());
        QVERIFY(!disk.busType.isEmpty());
        QVERIFY(disk.totalBytes > 0);
        QVERIFY(disk.media != pulse::core::MediaKind::Unknown);
    }

    for (const auto &volume : volumes) {
        qInfo() << "volume" << volume.mountPoint << volume.label
                << volume.totalBytes << volume.freeBytes
                << "disks:" << volume.diskIndices.size();
        QVERIFY(!volume.mountPoint.isEmpty());
        QVERIFY(volume.totalBytes > 0);
        QVERIFY(!volume.diskIndices.empty());
    }
}

void TestStorageProvider::readsNvmeTemperatureAndHealth()
{
    pulse::platform::StorageProvider provider;
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));

    std::vector<pulse::core::PhysicalDiskInfo> disks;
    std::vector<pulse::core::VolumeInfo> volumes;
    provider.sample(disks, volumes);

    int nvmeCount = 0;
    for (const auto &disk : disks) {
        if (disk.busType != QStringLiteral("NVMe")) {
            continue;
        }
        ++nvmeCount;

        qInfo() << "nvme" << disk.index << "temp:" << disk.temperatureC.value.value_or(-1.0)
                << "status:" << static_cast<int>(disk.temperatureC.status)
                << "detail:" << disk.temperatureC.detail
                << "health:" << static_cast<int>(disk.health.state)
                << "raw:" << Qt::hex << disk.health.rawCriticalWarning
                << "used:" << static_cast<int>(disk.health.percentageUsed);

        // 本机为 NVMe，SMART 在非管理员下可读；读不到则必须是带原因的 N/A
        if (disk.temperatureC.value.has_value()) {
            QCOMPARE(disk.temperatureC.status, DataStatus::Available);
            QVERIFY(*disk.temperatureC.value >= -40.0);
            QVERIFY(*disk.temperatureC.value <= 150.0);
            QVERIFY(disk.temperatureSampledAtMs > 0);
            QVERIFY2(disk.temperatureC.detail.contains(QStringLiteral("NVMe SMART")),
                     "温度必须标注来源");

            QVERIFY(disk.health.state != HealthState::Unknown);
            QVERIFY(disk.healthSampledAtMs > 0);
            QVERIFY(!disk.health.detail.isEmpty());
        } else {
            QCOMPARE(disk.temperatureC.status, DataStatus::Unavailable);
            QVERIFY(!disk.temperatureC.detail.isEmpty());
        }
    }

    QVERIFY2(nvmeCount > 0, "本机应至少有一块 NVMe");
}

void TestStorageProvider::temperatureBecomesStaleBetweenIntervals()
{
    pulse::platform::StorageProvider provider;
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));

    std::vector<pulse::core::PhysicalDiskInfo> disks;
    std::vector<pulse::core::VolumeInfo> volumes;

    provider.sample(disks, volumes);
    QVERIFY(!disks.empty());

    const auto first = disks.front().temperatureC;
    const qint64 firstAt = disks.front().temperatureSampledAtMs;
    if (!first.value.has_value()) {
        QSKIP("本机温度不可读，跳过 Stale 检查");
    }
    QCOMPARE(first.status, DataStatus::Available);

    provider.sample(disks, volumes);

    const auto second = disks.front().temperatureC;
    QCOMPARE(second.status, DataStatus::Stale);
    QVERIFY(second.value.has_value());
    QCOMPARE(*second.value, *first.value);
    QCOMPARE(disks.front().temperatureSampledAtMs, firstAt);
    QVERIFY2(second.detail.contains(QStringLiteral("Throttled")), "节流说明应写入 detail");
}

void TestStorageProvider::reportsSpeedsAfterPriming()
{
    pulse::platform::StorageProvider provider;
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));

    std::vector<pulse::core::PhysicalDiskInfo> disks;
    std::vector<pulse::core::VolumeInfo> volumes;

    provider.sample(disks, volumes);
    QTest::qWait(600);
    provider.sample(disks, volumes);

    QVERIFY(!disks.empty());
    const auto &disk = disks.front();
    QVERIFY2(disk.readBytesPerSec.value.has_value(), "第二帧应能读到读取速率");
    QVERIFY2(disk.writeBytesPerSec.value.has_value(), "第二帧应能读到写入速率");
    QVERIFY(*disk.readBytesPerSec.value >= 0.0);
    QVERIFY(*disk.writeBytesPerSec.value >= 0.0);
}

QTEST_MAIN(TestStorageProvider)
#include "tst_storage_provider.moc"
