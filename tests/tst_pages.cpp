#include <QtTest>

#include <QLabel>

#include "core/model/SystemSnapshot.h"
#include "ui/pages/CpuPage.h"
#include "ui/pages/GpuPage.h"
#include "ui/pages/MemoryPage.h"
#include "ui/pages/NetworkPage.h"
#include "ui/pages/OverviewPage.h"
#include "ui/pages/PowerPage.h"
#include "ui/pages/SettingsPage.h"
#include "ui/pages/StoragePage.h"
#include "ui/widgets/HardwareVisual.h"

class TestPages : public QObject
{
    Q_OBJECT

private slots:
    void pagesHaveExpectedObjectNames();
    void pagesRenderNaWithEmptySnapshot();
    void everyHardwareDetailPageHasItsOwnIllustration();
};

void TestPages::pagesHaveExpectedObjectNames()
{
    pulse::ui::CpuPage cpu;
    pulse::ui::GpuPage gpu;
    pulse::ui::MemoryPage memory;
    pulse::ui::StoragePage storage;
    pulse::ui::NetworkPage network;
    pulse::ui::PowerPage power;
    pulse::ui::SettingsPage settings;

    QCOMPARE(cpu.objectName(), QStringLiteral("cpuPage"));
    QCOMPARE(gpu.objectName(), QStringLiteral("gpuPage"));
    QCOMPARE(memory.objectName(), QStringLiteral("memoryPage"));
    QCOMPARE(storage.objectName(), QStringLiteral("storagePage"));
    QCOMPARE(network.objectName(), QStringLiteral("networkPage"));
    QCOMPARE(power.objectName(), QStringLiteral("powerPage"));
    QCOMPARE(settings.objectName(), QStringLiteral("settingsPage"));
}

void TestPages::pagesRenderNaWithEmptySnapshot()
{
    const pulse::core::SystemSnapshot empty;

    pulse::ui::CpuPage cpu;
    cpu.setSnapshot(empty);
    const auto cpuValues = cpu.findChildren<QLabel *>(QStringLiteral("metricTileValue"));
    QVERIFY(!cpuValues.isEmpty());
    QCOMPARE(cpuValues.first()->text(), QStringLiteral("N/A"));

    pulse::ui::GpuPage gpu;
    gpu.setSnapshot(empty);
    const auto gpuValues = gpu.findChildren<QLabel *>(QStringLiteral("metricTileValue"));
    QVERIFY(!gpuValues.isEmpty());
    QCOMPARE(gpuValues.first()->text(), QStringLiteral("N/A"));

    pulse::ui::MemoryPage memory;
    memory.setSnapshot(empty);
    QCOMPARE(memory.findChildren<QLabel *>(QStringLiteral("metricTileValue")).first()->text(),
             QStringLiteral("N/A"));

    pulse::ui::NetworkPage network;
    network.setSnapshot(empty);
    QCOMPARE(network.findChildren<QLabel *>(QStringLiteral("metricTileValue")).first()->text(),
             QStringLiteral("N/A"));

    pulse::ui::PowerPage power;
    power.setSnapshot(empty);
    QCOMPARE(power.findChildren<QLabel *>(QStringLiteral("metricTileValue")).first()->text(),
             QStringLiteral("N/A"));
}

void TestPages::everyHardwareDetailPageHasItsOwnIllustration()
{
    pulse::ui::CpuPage cpu;
    pulse::ui::GpuPage gpu;
    pulse::ui::MemoryPage memory;
    pulse::ui::StoragePage storage;
    pulse::ui::NetworkPage network;
    pulse::ui::PowerPage power;

    QCOMPARE(cpu.findChildren<pulse::ui::HardwareVisual *>().size(), 1);
    QCOMPARE(gpu.findChildren<pulse::ui::HardwareVisual *>().size(), 1);
    QCOMPARE(memory.findChildren<pulse::ui::HardwareVisual *>().size(), 1);
    QCOMPARE(storage.findChildren<pulse::ui::HardwareVisual *>().size(), 1);
    QCOMPARE(network.findChildren<pulse::ui::HardwareVisual *>().size(), 1);
    QCOMPARE(power.findChildren<pulse::ui::HardwareVisual *>().size(), 1);
}

QTEST_MAIN(TestPages)
#include "tst_pages.moc"
