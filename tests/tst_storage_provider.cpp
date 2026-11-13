#include <QtTest>

#include <vector>

#include "core/model/SystemSnapshot.h"
#include "platform/win/StorageProvider.h"

class TestStorageProvider : public QObject
{
    Q_OBJECT

private slots:
    void initializesAndSamples();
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
                << static_cast<int>(disk.media) << disk.totalBytes << "bytes"
                << "temp:" << disk.temperatureC.value.value_or(-1.0);
        QVERIFY(!disk.model.isEmpty());
        QVERIFY(!disk.busType.isEmpty());
        QVERIFY(disk.totalBytes > 0);
        QVERIFY(disk.media != pulse::core::MediaKind::Unknown);
        // T3 尚未接入温度/健康：必须保持默认 Loading（N/A），不得伪造数值
        QVERIFY(!disk.temperatureC.value.has_value());
        QCOMPARE(disk.health.state, pulse::core::HealthState::Unknown);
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

void TestStorageProvider::reportsSpeedsAfterPriming()
{
    pulse::platform::StorageProvider provider;
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));

    std::vector<pulse::core::PhysicalDiskInfo> disks;
    std::vector<pulse::core::VolumeInfo> volumes;

    provider.sample(disks, volumes);      // 首帧：PDH 建立基线
    QTest::qWait(600);
    provider.sample(disks, volumes);      // 第二帧：应有速率

    QVERIFY(!disks.empty());
    const auto &disk = disks.front();
    QVERIFY2(disk.readBytesPerSec.value.has_value(), "第二帧应能读到读取速率");
    QVERIFY2(disk.writeBytesPerSec.value.has_value(), "第二帧应能读到写入速率");
    QVERIFY(*disk.readBytesPerSec.value >= 0.0);
    QVERIFY(*disk.writeBytesPerSec.value >= 0.0);
}

QTEST_MAIN(TestStorageProvider)
#include "tst_storage_provider.moc"