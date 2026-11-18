#include <QtTest>

#include <QLabel>
#include <QPushButton>

#include "core/model/SystemSnapshot.h"
#include "core/store/SnapshotStore.h"
#include "ui/pages/CpuPage.h"
#include "ui/pages/GpuPage.h"
#include "ui/pages/MemoryPage.h"
#include "ui/pages/NetworkPage.h"
#include "ui/pages/OverviewPage.h"
#include "ui/pages/PowerPage.h"
#include "ui/pages/SettingsPage.h"
#include "ui/pages/StoragePage.h"
#include "ui/widgets/HardwareVisual.h"
#include "ui/widgets/LineChart.h"
#include "ui/widgets/RangeSelector.h"

class TestPages : public QObject
{
    Q_OBJECT

private slots:
    void pagesHaveExpectedObjectNames();
    void pagesRenderNaWithEmptySnapshot();
    void everyHardwareDetailPageHasItsOwnIllustration();
    void gpuSelectorAppearsForMultipleGpus();
    void gpuSelectorHiddenForSingleGpu();
    void gpuSelectorDefaultsToPrimaryGpu();
    void switchingGpuUpdatesAllMetrics();
    void selectionSurvivesGpuReordering();
    void selectionFallsBackWhenGpuDisappears();
    void emptyGpuListStaysSafe();
    void detailPagesExposeRangeSelector();
    void gpuChartsFollowSelectedDevice();
    void gpuMemorySectionShowsRealValues();
    void gpuDetailTableShowsMemoryTemperatureRow();
    void cpuHistoryStoreToChartPipeline();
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


namespace {

pulse::core::GpuInfo makeGpu(const QString &name, const QString &vendor, quint16 vendorId,
                             quint16 deviceId, bool primary, double usage, double temperature)
{
    pulse::core::GpuInfo gpu;
    gpu.name = name;
    gpu.vendor = vendor;
    gpu.vendorId = vendorId;
    gpu.deviceId = deviceId;
    gpu.isPrimary = primary;
    gpu.usagePercent = pulse::core::Metric<double>::available(usage);
    gpu.temperatureC = pulse::core::Metric<double>::available(temperature);
    gpu.vramUsedBytes = pulse::core::Metric<quint64>::available(2ull * 1024ull * 1024ull * 1024ull);
    gpu.vramTotalBytes = pulse::core::Metric<quint64>::available(4ull * 1024ull * 1024ull * 1024ull);
    return gpu;
}

pulse::core::SystemSnapshot twoGpuSnapshot()
{
    pulse::core::SystemSnapshot snapshot;
    snapshot.gpus.push_back(makeGpu(QStringLiteral("NVIDIA GeForce RTX 3050 Laptop GPU"),
                                    QStringLiteral("NVIDIA"), 0x10DE, 0x25A2, false, 55.0, 60.0));
    snapshot.gpus.push_back(makeGpu(QStringLiteral("Intel(R) UHD Graphics"),
                                    QStringLiteral("Intel"), 0x8086, 0x9A68, true, 10.0, 45.0));
    return snapshot;
}

QList<QPushButton *> selectorButtons(pulse::ui::GpuPage &page)
{
    return page.findChildren<QPushButton *>(QStringLiteral("gpuSelectorButton"));
}

QPushButton *buttonContaining(pulse::ui::GpuPage &page, const QString &textPart)
{
    const auto buttons = selectorButtons(page);
    for (auto *button : buttons) {
        if (button->text().contains(textPart)) {
            return button;
        }
    }
    return nullptr;
}

QString tileText(pulse::ui::GpuPage &page, int index)
{
    const auto labels = page.findChildren<QLabel *>(QStringLiteral("metricTileValue"));
    if (index < 0 || index >= labels.size()) {
        return QString();
    }
    return labels.at(index)->text();
}

QString checkedButtonText(pulse::ui::GpuPage &page)
{
    const auto buttons = selectorButtons(page);
    for (auto *button : buttons) {
        if (button->isChecked()) {
            return button->text();
        }
    }
    return QString();
}

} // namespace

void TestPages::gpuSelectorAppearsForMultipleGpus()
{
    pulse::ui::GpuPage page;
    page.setSnapshot(twoGpuSnapshot());

    auto *selector = page.findChild<QWidget *>(QStringLiteral("gpuSelector"));
    QVERIFY(selector != nullptr);
    QVERIFY2(!selector->isHidden(), "双 GPU 时选择器必须可见");
    QCOMPARE(selectorButtons(page).size(), 2);
}

void TestPages::gpuSelectorHiddenForSingleGpu()
{
    pulse::core::SystemSnapshot single;
    single.gpus.push_back(makeGpu(QStringLiteral("Intel(R) UHD Graphics"), QStringLiteral("Intel"),
                                  0x8086, 0x9A68, true, 10.0, 45.0));

    pulse::ui::GpuPage page;
    page.setSnapshot(single);

    auto *selector = page.findChild<QWidget *>(QStringLiteral("gpuSelector"));
    QVERIFY(selector != nullptr);
    QVERIFY2(selector->isHidden(), "单 GPU 时选择器必须隐藏");
}

void TestPages::gpuSelectorDefaultsToPrimaryGpu()
{
    pulse::ui::GpuPage page;
    page.setSnapshot(twoGpuSnapshot());

    QVERIFY2(checkedButtonText(page).contains(QStringLiteral("Intel")),
             "默认必须选中主 GPU（本快照中 Intel 为主）");
    QCOMPARE(tileText(page, 1), QStringLiteral("45 °C"));
}

void TestPages::switchingGpuUpdatesAllMetrics()
{
    pulse::ui::GpuPage page;
    page.setSnapshot(twoGpuSnapshot());

    QPushButton *nvidia = buttonContaining(page, QStringLiteral("NVIDIA"));
    QVERIFY(nvidia != nullptr);
    nvidia->click();

    QVERIFY(checkedButtonText(page).contains(QStringLiteral("NVIDIA")));
    QCOMPARE(tileText(page, 0), QStringLiteral("55 %"));    // 使用率
    QCOMPARE(tileText(page, 1), QStringLiteral("60 °C"));   // 温度
}

void TestPages::selectionSurvivesGpuReordering()
{
    pulse::ui::GpuPage page;
    page.setSnapshot(twoGpuSnapshot());
    buttonContaining(page, QStringLiteral("NVIDIA"))->click();

    // 顺序反转后再来一帧：必须仍选中 NVIDIA
    pulse::core::SystemSnapshot reordered = twoGpuSnapshot();
    std::swap(reordered.gpus[0], reordered.gpus[1]);
    page.setSnapshot(reordered);

    QVERIFY2(checkedButtonText(page).contains(QStringLiteral("NVIDIA")),
             "数组顺序变化后不得切换到其它设备");
    QCOMPARE(tileText(page, 1), QStringLiteral("60 °C"));
}

void TestPages::selectionFallsBackWhenGpuDisappears()
{
    pulse::ui::GpuPage page;
    page.setSnapshot(twoGpuSnapshot());
    buttonContaining(page, QStringLiteral("NVIDIA"))->click();

    // 选中的 NVIDIA 消失，只剩 Intel（主卡）
    pulse::core::SystemSnapshot onlyIntel;
    onlyIntel.gpus.push_back(makeGpu(QStringLiteral("Intel(R) UHD Graphics"), QStringLiteral("Intel"),
                                     0x8086, 0x9A68, true, 10.0, 45.0));
    page.setSnapshot(onlyIntel);

    QCOMPARE(tileText(page, 1), QStringLiteral("45 °C"));
    auto *selector = page.findChild<QWidget *>(QStringLiteral("gpuSelector"));
    QVERIFY(selector->isHidden());
}

void TestPages::emptyGpuListStaysSafe()
{
    pulse::ui::GpuPage page;
    page.setSnapshot(pulse::core::SystemSnapshot());

    QCOMPARE(tileText(page, 1), QStringLiteral("N/A"));
    auto *selector = page.findChild<QWidget *>(QStringLiteral("gpuSelector"));
    QVERIFY(selector != nullptr);
    QVERIFY(selector->isHidden());
}


void TestPages::detailPagesExposeRangeSelector()
{
    pulse::ui::CpuPage cpu;
    pulse::ui::GpuPage gpu;
    pulse::ui::MemoryPage memory;
    pulse::ui::StoragePage storage;
    pulse::ui::NetworkPage network;

    QVERIFY(cpu.findChild<QWidget *>(QStringLiteral("rangeSelector")) != nullptr);
    QVERIFY(gpu.findChild<QWidget *>(QStringLiteral("rangeSelector")) != nullptr);
    QVERIFY(memory.findChild<QWidget *>(QStringLiteral("rangeSelector")) != nullptr);
    QVERIFY(storage.findChild<QWidget *>(QStringLiteral("rangeSelector")) != nullptr);
    QVERIFY(network.findChild<QWidget *>(QStringLiteral("rangeSelector")) != nullptr);
}

void TestPages::gpuChartsFollowSelectedDevice()
{
    pulse::ui::GpuPage page;

    pulse::core::SystemSnapshot snapshot = twoGpuSnapshot();
    page.setSnapshot(snapshot);

    pulse::core::HistorySnapshot history;
    history.cpuUsage.timestampsMs = {1000, 2000};
    history.cpuUsage.values = {5.0, 6.0};

    pulse::core::GpuHistoryEntry nvidia;
    nvidia.deviceKey = pulse::core::gpuDeviceKey(snapshot.gpus.at(0));
    nvidia.usage.timestampsMs = {1000, 2000};
    nvidia.usage.values = {10.0, 11.0};

    pulse::core::GpuHistoryEntry intel;
    intel.deviceKey = pulse::core::gpuDeviceKey(snapshot.gpus.at(1));
    intel.usage.timestampsMs = {1000, 2000};
    intel.usage.values = {90.0, 91.0};

    history.gpus = {nvidia, intel};
    page.applyHistory(history);

    const auto charts = page.findChildren<pulse::ui::LineChart *>();
    QCOMPARE(charts.size(), 1);   // 只剩使用率历史

    // 默认选中主 GPU（Intel）：使用率 91
    QCOMPARE(charts.at(0)->series().size(), std::size_t(1));
    QCOMPARE(*charts.at(0)->series().at(0).points.back(), 91.0);

    // 切到 NVIDIA 后曲线随之切换
    buttonContaining(page, QStringLiteral("NVIDIA"))->click();
    QCOMPARE(*charts.at(0)->series().at(0).points.back(), 11.0);
}


void TestPages::gpuMemorySectionShowsRealValues()
{
    pulse::ui::GpuPage page;

    pulse::core::SystemSnapshot snapshot = twoGpuSnapshot();
    snapshot.gpus[1].vramTotalBytes = pulse::core::Metric<quint64>::available(8ull * 1024 * 1024 * 1024);
    snapshot.gpus[1].vramUsedBytes = pulse::core::Metric<quint64>::available(4ull * 1024 * 1024 * 1024);
    snapshot.gpus[1].vramFreeBytes = pulse::core::Metric<quint64>::available(4ull * 1024 * 1024 * 1024);
    snapshot.gpus[1].memoryUsagePercent = pulse::core::Metric<double>::available(50.0);
    snapshot.gpus[1].isPrimary = true;

    page.setSnapshot(snapshot);

    auto *text = page.findChild<QLabel *>(QStringLiteral("gpuMemoryText"));
    auto *percent = page.findChild<QLabel *>(QStringLiteral("gpuMemoryPercent"));
    auto *freeLabel = page.findChild<QLabel *>(QStringLiteral("gpuMemoryFree"));
    QVERIFY(text != nullptr);
    QVERIFY(percent != nullptr);
    QVERIFY(freeLabel != nullptr);

    QCOMPARE(text->text(), QStringLiteral("4.0 GB / 8.0 GB"));
    QVERIFY(percent->text().startsWith(QStringLiteral("50.0%")));
    QVERIFY(freeLabel->text().contains(QStringLiteral("4.0 GB")));

    // 切到 NVIDIA：显示该卡自己的显存（1 GB / 4 GB，25%），不得串用 Intel 的 4/8
    snapshot.gpus[0].vramTotalBytes = pulse::core::Metric<quint64>::available(4ull * 1024 * 1024 * 1024);
    snapshot.gpus[0].vramUsedBytes = pulse::core::Metric<quint64>::available(1ull * 1024 * 1024 * 1024);
    snapshot.gpus[0].vramFreeBytes = pulse::core::Metric<quint64>::available(3ull * 1024 * 1024 * 1024);
    snapshot.gpus[0].memoryUsagePercent = pulse::core::Metric<double>::available(25.0);
    page.setSnapshot(snapshot);

    buttonContaining(page, QStringLiteral("NVIDIA"))->click();
    QCOMPARE(text->text(), QStringLiteral("1.0 GB / 4.0 GB"));
    QVERIFY(percent->text().startsWith(QStringLiteral("25.0%")));
}


void TestPages::gpuDetailTableShowsMemoryTemperatureRow()
{
    pulse::ui::GpuPage page;

    pulse::core::SystemSnapshot snapshot = twoGpuSnapshot();
    snapshot.gpus[1].isPrimary = true;
    snapshot.gpus[1].memoryTemperatureC = pulse::core::Metric<double>::available(72.0);
    page.setSnapshot(snapshot);

    const auto labels = page.findChildren<QLabel *>();
    bool hasKey = false;
    bool hasValue = false;
    for (const auto *label : labels) {
        if (label->text() == QStringLiteral("显存温度")) {
            hasKey = true;
        }
        if (label->text() == QStringLiteral("72 °C")) {
            hasValue = true;
        }
    }
    QVERIFY2(hasKey, "详情表必须包含显存温度行");
    QVERIFY2(hasValue, "显存温度值必须绑定到当前设备");

    // 不可用时显示 N/A，不得显示 0
    snapshot.gpus[1].memoryTemperatureC =
        pulse::core::Metric<double>::unavailable(QStringLiteral("memory temperature unsupported (3)"));
    page.setSnapshot(snapshot);
    bool hasNa = false;
    for (const auto *label : page.findChildren<QLabel *>()) {
        if (label->text() == QStringLiteral("N/A")) {
            hasNa = true;
        }
    }
    QVERIFY2(hasNa, "不可用时应显示 N/A");
}


void TestPages::cpuHistoryStoreToChartPipeline()
{
    pulse::core::SnapshotStore store(10);
    for (int i = 0; i < 5; ++i) {
        pulse::core::SystemSnapshot snapshot;
        snapshot.timestampMs = 1000 + i * 1000;
        snapshot.cpu.usagePercent = pulse::core::Metric<double>::available(10.0 + i);
        store.append(snapshot);
    }

    pulse::ui::CpuPage page;
    page.applyHistory(store.historySnapshot());

    const auto charts = page.findChildren<pulse::ui::LineChart *>();
    QCOMPARE(charts.size(), 1);
    const auto &series = charts.first()->series();
    QCOMPARE(series.size(), std::size_t(1));
    QCOMPARE(series.at(0).points.size(), std::size_t(5));
    QCOMPARE(*series.at(0).points.back(), 14.0);
}

QTEST_MAIN(TestPages)
#include "tst_pages.moc"
