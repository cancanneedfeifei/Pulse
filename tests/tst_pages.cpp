#include <QtTest>

#include <QCoreApplication>
#include <QEvent>
#include <QLabel>
#include <QPushButton>

#include "core/model/SystemSnapshot.h"
#include "core/store/SnapshotStore.h"
#include "core/net/DiagnosisController.h"
#include "core/speedtest/SpeedTestController.h"
#include "core/wifi/WifiSwitchController.h"
#include "ui/pages/CpuPage.h"
#include "ui/pages/GpuPage.h"
#include "ui/pages/MemoryPage.h"
#include "ui/pages/NetworkPage.h"
#include "ui/pages/OverviewPage.h"
#include "ui/pages/PowerPage.h"
#include "ui/pages/SettingsPage.h"
#include "ui/pages/StoragePage.h"
#include "ui/widgets/HardwareVisual.h"
#include "ui/widgets/KeyValueTable.h"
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
    void storageSelectorAppearsForMultipleDisks();
    void storageSelectorHiddenForSingleDisk();
    void switchingDiskUpdatesMetricsAndVolumes();
    void storageChartFollowsSelectedDisk();
    void storageSelectionFallsBackWhenDiskDisappears();
    void storageTableRowsAreReusedAcrossTicks();
    void wifiPanelHiddenWithoutWirelessNic();
    void wifiPanelShows5GHzAsHealthy();
    void wifiPanelWarnsOn24GHzAndSwitches();
    void networkDiagnosisButtonOpensDialog();
    void diagnosisRowsShowSpinnerWhileRunning();
    void connPanelWarnsOnDeadProxy();
    void connPanelOkWhenProxyDisabled();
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

// ---- 存储页多盘选择 ----

pulse::core::PhysicalDiskInfo makeDisk(int index, const QString &model, pulse::core::MediaKind media,
                                       double temperatureC, double readMBs, double writeMBs)
{
    constexpr double mb = 1024.0 * 1024.0;

    pulse::core::PhysicalDiskInfo disk;
    disk.index = index;
    disk.model = model;
    disk.busType = QStringLiteral("SATA");
    disk.media = media;
    disk.totalBytes = 500ull * 1024ull * 1024ull * 1024ull;
    disk.temperatureC = pulse::core::Metric<double>::available(temperatureC);
    disk.readBytesPerSec = pulse::core::Metric<double>::available(readMBs * mb);
    disk.writeBytesPerSec = pulse::core::Metric<double>::available(writeMBs * mb);
    disk.health.state = pulse::core::HealthState::Good;
    return disk;
}

pulse::core::VolumeInfo makeVolume(const QString &mountPoint, const QString &label,
                                   std::vector<int> diskIndices)
{
    pulse::core::VolumeInfo volume;
    volume.mountPoint = mountPoint;
    volume.label = label;
    volume.totalBytes = 500ull * 1024ull * 1024ull * 1024ull;
    volume.freeBytes = 100ull * 1024ull * 1024ull * 1024ull;
    volume.diskIndices = std::move(diskIndices);
    return volume;
}

pulse::core::SystemSnapshot twoDiskSnapshot()
{
    pulse::core::SystemSnapshot snapshot;
    snapshot.physicalDisks.push_back(
        makeDisk(0, QStringLiteral("Samsung SSD 980"), pulse::core::MediaKind::Ssd, 40.0, 1.0, 0.5));
    snapshot.physicalDisks.push_back(
        makeDisk(1, QStringLiteral("WDC WD20EZBX"), pulse::core::MediaKind::Hdd, 35.0, 2.0, 1.0));
    snapshot.volumes.push_back(makeVolume(QStringLiteral("C:\\"), QStringLiteral("系统"), {0}));
    snapshot.volumes.push_back(makeVolume(QStringLiteral("D:\\"), QString(), {1}));
    return snapshot;
}

QList<QPushButton *> storageSelectorButtons(pulse::ui::StoragePage &page)
{
    return page.findChildren<QPushButton *>(QStringLiteral("storageSelectorButton"));
}

QPushButton *storageButtonContaining(pulse::ui::StoragePage &page, const QString &textPart)
{
    const auto buttons = storageSelectorButtons(page);
    for (auto *button : buttons) {
        if (button->text().contains(textPart)) {
            return button;
        }
    }
    return nullptr;
}

QString storageTileText(pulse::ui::StoragePage &page, int index)
{
    const auto labels = page.findChildren<QLabel *>(QStringLiteral("metricTileValue"));
    if (index < 0 || index >= labels.size()) {
        return QString();
    }
    return labels.at(index)->text();
}

QString checkedStorageButtonText(pulse::ui::StoragePage &page)
{
    for (auto *button : storageSelectorButtons(page)) {
        if (button->isChecked()) {
            return button->text();
        }
    }
    return QString();
}

bool hasLabelText(pulse::ui::StoragePage &page, const QString &text)
{
    for (const auto *label : page.findChildren<QLabel *>()) {
        if (label->text() == text) {
            return true;
        }
    }
    return false;
}

bool hasLabelContaining(pulse::ui::StoragePage &page, const QString &textPart)
{
    for (const auto *label : page.findChildren<QLabel *>()) {
        if (label->text().contains(textPart)) {
            return true;
        }
    }
    return false;
}

/// KeyValueTable::clear() 用 deleteLater 释放旧行；断言"旧行已消失"前必须先处理延迟删除。
void flushDeferredDeletes()
{
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

// ---- Wi-Fi 频段 ----

pulse::core::SystemSnapshot wifiSnapshot(pulse::core::WifiBand band, quint32 channel,
                                         const QString &radio)
{
    pulse::core::SystemSnapshot snapshot;
    pulse::core::NetworkInfo nic;
    nic.name = QStringLiteral("Realtek 8821CE Wireless LAN 802.11ac PCI-E NIC");
    nic.type = QStringLiteral("Wi-Fi");
    nic.isUp = true;
    nic.isWireless = true;
    nic.ssid = QStringLiteral("HUAWEI-004R7F");
    nic.radioType = radio;
    nic.channel = channel;
    nic.band = band;
    nic.phyRxRateKbps = 260000;
    nic.signalQuality = 100;
    nic.bandPreferred = pulse::core::isPreferredWifiBand(band);
    snapshot.network.push_back(nic);
    return snapshot;
}

class FakeWifiSwitchController : public pulse::core::WifiSwitchController
{
public:
    explicit FakeWifiSwitchController(QObject *parent = nullptr)
        : WifiSwitchController(parent)
    {
    }

    void start() override
    {
        ++startCount;
        m_running = true;
    }
    bool isRunning() const override { return m_running; }

    void sendResult(const pulse::core::WifiSwitchResult &value)
    {
        m_running = false;
        emit finished(value);
    }

    int startCount = 0;

private:
    bool m_running = false;
};

class FakeDiagnosisController : public pulse::core::DiagnosisController
{
public:
    explicit FakeDiagnosisController(QObject *parent = nullptr)
        : DiagnosisController(parent)
    {
    }

    void start() override { ++startCount; }
    void cancel() override { ++cancelCount; }
    bool isRunning() const override { return false; }

    void emitStarted(int index) { emit itemStarted(index); }
    void emitItem(int index, const pulse::core::DiagnosisItem &item) { emit itemReady(index, item); }

    int startCount = 0;
    int cancelCount = 0;
};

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

void TestPages::storageSelectorAppearsForMultipleDisks()
{
    pulse::ui::StoragePage page;
    page.setSnapshot(twoDiskSnapshot());

    auto *selector = page.findChild<QWidget *>(QStringLiteral("storageSelector"));
    QVERIFY(selector != nullptr);
    QVERIFY2(!selector->isHidden(), "多盘时选择器必须可见");
    QCOMPARE(storageSelectorButtons(page).size(), 2);
}

void TestPages::storageSelectorHiddenForSingleDisk()
{
    pulse::core::SystemSnapshot single;
    single.physicalDisks.push_back(
        makeDisk(0, QStringLiteral("Samsung SSD 980"), pulse::core::MediaKind::Ssd, 40.0, 1.0, 0.5));

    pulse::ui::StoragePage page;
    page.setSnapshot(single);

    auto *selector = page.findChild<QWidget *>(QStringLiteral("storageSelector"));
    QVERIFY(selector != nullptr);
    QVERIFY2(selector->isHidden(), "单盘时选择器必须隐藏");
    QCOMPARE(storageTileText(page, 0), QStringLiteral("40 °C"));
}

void TestPages::switchingDiskUpdatesMetricsAndVolumes()
{
    pulse::ui::StoragePage page;
    page.setSnapshot(twoDiskSnapshot());
    flushDeferredDeletes();

    // 默认选中第一块盘（PhysicalDiskN 升序）
    QVERIFY(checkedStorageButtonText(page).contains(QStringLiteral("Samsung")));
    QCOMPARE(storageTileText(page, 0), QStringLiteral("40 °C"));
    QVERIFY2(hasLabelContaining(page, QStringLiteral("卷 C:")), "应只列出选中盘上的卷");
    QVERIFY2(!hasLabelContaining(page, QStringLiteral("卷 D:")), "不得列出其它盘的卷");

    QPushButton *wdc = storageButtonContaining(page, QStringLiteral("WDC"));
    QVERIFY(wdc != nullptr);
    wdc->click();
    flushDeferredDeletes();

    QVERIFY(checkedStorageButtonText(page).contains(QStringLiteral("WDC")));
    QCOMPARE(storageTileText(page, 0), QStringLiteral("35 °C"));
    QCOMPARE(storageTileText(page, 1), QStringLiteral("2.0 MB/s"));
    QCOMPARE(storageTileText(page, 3), QStringLiteral("良好"));
    QVERIFY(hasLabelText(page, QStringLiteral("WDC WD20EZBX")));
    QVERIFY(hasLabelContaining(page, QStringLiteral("卷 D:")));
    QVERIFY(!hasLabelContaining(page, QStringLiteral("卷 C:")));
}

void TestPages::storageChartFollowsSelectedDisk()
{
    constexpr double mb = 1024.0 * 1024.0;

    pulse::ui::StoragePage page;
    page.setSnapshot(twoDiskSnapshot());

    pulse::core::HistorySnapshot history;

    pulse::core::DiskHistoryEntry first;
    first.diskIndex = 0;
    first.read.timestampsMs = {1000, 2000};
    first.read.values = {1.0 * mb, 3.0 * mb};

    pulse::core::DiskHistoryEntry second;
    second.diskIndex = 1;
    second.read.timestampsMs = {1000, 2000};
    second.read.values = {5.0 * mb, 7.0 * mb};

    history.disks = {first, second};
    page.applyHistory(history);

    const auto charts = page.findChildren<pulse::ui::LineChart *>();
    QCOMPARE(charts.size(), 1);
    QCOMPARE(charts.at(0)->series().size(), std::size_t(2));
    QCOMPARE(*charts.at(0)->series().at(0).points.back(), 3.0);

    storageButtonContaining(page, QStringLiteral("WDC"))->click();
    QCOMPARE(*charts.at(0)->series().at(0).points.back(), 7.0);
}

void TestPages::storageSelectionFallsBackWhenDiskDisappears()
{
    pulse::ui::StoragePage page;
    page.setSnapshot(twoDiskSnapshot());
    storageButtonContaining(page, QStringLiteral("WDC"))->click();

    // 选中的 1 号盘消失，只剩 0 号盘
    pulse::core::SystemSnapshot onlyFirst = twoDiskSnapshot();
    onlyFirst.physicalDisks.pop_back();
    onlyFirst.volumes.pop_back();
    page.setSnapshot(onlyFirst);

    QCOMPARE(storageTileText(page, 0), QStringLiteral("40 °C"));
    auto *selector = page.findChild<QWidget *>(QStringLiteral("storageSelector"));
    QVERIFY(selector->isHidden());
}

void TestPages::storageTableRowsAreReusedAcrossTicks()
{
    pulse::ui::StoragePage page;
    page.setSnapshot(twoDiskSnapshot());

    auto *table = page.findChild<pulse::ui::KeyValueTable *>();
    QVERIFY(table != nullptr);
    const int rows = table->rowCount();
    QVERIFY(rows > 0);

    const auto before = table->findChildren<QLabel *>(QStringLiteral("kvValue"));
    QCOMPARE(before.size(), rows);

    // 下一帧刷新：必须原地改文本（重建会让页面高度塌陷，滚动条被夹回上方）
    page.setSnapshot(twoDiskSnapshot());
    const auto after = table->findChildren<QLabel *>(QStringLiteral("kvValue"));
    QCOMPARE(after.size(), rows);
    QCOMPARE(after.at(0), before.at(0));
}

void TestPages::wifiPanelHiddenWithoutWirelessNic()
{
    pulse::ui::NetworkPage page;

    pulse::core::SystemSnapshot snapshot;
    pulse::core::NetworkInfo wired;
    wired.name = QStringLiteral("Intel(R) Ethernet Connection I219-V");
    wired.type = QStringLiteral("Ethernet");
    wired.isUp = true;
    snapshot.network.push_back(wired);
    page.setSnapshot(snapshot);

    auto *panel = page.findChild<QWidget *>(QStringLiteral("wifiPanel"));
    QVERIFY(panel != nullptr);
    QVERIFY2(panel->isHidden(), "没有无线网卡时 Wi-Fi 面板应隐藏");
}

void TestPages::wifiPanelShows5GHzAsHealthy()
{
    pulse::ui::NetworkPage page;
    FakeWifiSwitchController fake;
    page.setWifiSwitchController(&fake);
    page.setSnapshot(wifiSnapshot(pulse::core::WifiBand::Band5GHz, 149, QStringLiteral("802.11ac")));

    auto *panel = page.findChild<QWidget *>(QStringLiteral("wifiPanel"));
    QVERIFY(!panel->isHidden());

    auto *hint = page.findChild<QLabel *>(QStringLiteral("wifiHint"));
    QVERIFY(hint != nullptr);
    QVERIFY2(hint->text().contains(QStringLiteral("5 GHz")), "提示应显示当前频段");
    QVERIFY2(hint->text().contains(QStringLiteral("频段正常")), "5GHz 应判为正常");
    QCOMPARE(hint->property("level").toString(), QStringLiteral("ok"));

    auto *button = page.findChild<QPushButton *>(QStringLiteral("wifiSwitchButton"));
    QVERIFY(button != nullptr);
    QVERIFY2(button->isHidden(), "已在 5GHz 时不应显示切换按钮");

    bool hasChannelValue = false;
    for (const auto *label : page.findChildren<QLabel *>()) {
        if (label->text() == QStringLiteral("149")) {
            hasChannelValue = true;
        }
    }
    QVERIFY2(hasChannelValue, "频段面板应显示信道号");
}

void TestPages::wifiPanelWarnsOn24GHzAndSwitches()
{
    pulse::ui::NetworkPage page;
    FakeWifiSwitchController fake;
    page.setWifiSwitchController(&fake);
    page.setSnapshot(
        wifiSnapshot(pulse::core::WifiBand::Band2_4GHz, 1, QStringLiteral("802.11n")));

    auto *hint = page.findChild<QLabel *>(QStringLiteral("wifiHint"));
    QVERIFY(hint->text().contains(QStringLiteral("2.4 GHz")));
    QVERIFY(hint->text().contains(QStringLiteral("建议切到 5 GHz")));
    QCOMPARE(hint->property("level").toString(), QStringLiteral("warn"));

    auto *button = page.findChild<QPushButton *>(QStringLiteral("wifiSwitchButton"));
    QVERIFY(!button->isHidden());
    QVERIFY(button->isEnabled());

    button->click();
    QCOMPARE(fake.startCount, 1);
    QCOMPARE(button->text(), QStringLiteral("正在切换…"));
    QVERIFY2(!button->isEnabled(), "切换中按钮必须禁用");

    pulse::core::WifiSwitchResult result;
    result.ok = true;
    result.message = QStringLiteral("已切到 5 GHz（信道 149，260 Mbps）");
    fake.sendResult(result);

    QCOMPARE(button->text(), QStringLiteral("切到 5 GHz"));
    QVERIFY(hint->text().contains(QStringLiteral("已切到 5 GHz")));
    QCOMPARE(hint->property("level").toString(), QStringLiteral("ok"));
}

void TestPages::diagnosisRowsShowSpinnerWhileRunning()
{
    pulse::ui::NetworkPage page;
    FakeDiagnosisController fake;
    page.setDiagnosisController(&fake);

    auto *button = page.findChild<QPushButton *>(QStringLiteral("diagnosisButton"));
    QVERIFY(button != nullptr);
    button->click();

    auto *dialog = page.findChild<QWidget *>(QStringLiteral("diagnosisDialog"));
    QVERIFY(dialog != nullptr);
    const auto rows = dialog->findChildren<QWidget *>(QStringLiteral("diagnosisRow"));
    QCOMPARE(rows.size(), 6);

    fake.emitStarted(2);
    auto *spinner = rows.at(2)->findChild<QWidget *>(QStringLiteral("diagnosisSpinner"));
    QVERIFY(spinner != nullptr);
    QVERIFY2(!spinner->isHidden(), "正在检测的行必须显示转圈动画");
    auto *summary = rows.at(2)->findChild<QLabel *>(QStringLiteral("diagnosisRowSummary"));
    QVERIFY(summary != nullptr);
    QCOMPARE(summary->text(), QStringLiteral("正在检测…"));

    for (int index = 0; index < rows.size(); ++index) {
        if (index == 2) {
            continue;
        }
        auto *other = rows.at(index)->findChild<QWidget *>(QStringLiteral("diagnosisSpinner"));
        QVERIFY2(other == nullptr || other->isHidden(), "未开始的行不应出现转圈动画");
    }

    pulse::core::DiagnosisItem item;
    item.check = pulse::core::DiagnosisCheck::Protocol;
    item.status = pulse::core::DiagnosisStatus::Fail;
    item.summary = QStringLiteral("测试结论");
    fake.emitItem(2, item);

    QVERIFY2(spinner->isHidden(), "结果到达后转圈动画必须收起");
    QCOMPARE(summary->text(), QStringLiteral("测试结论"));
}

void TestPages::connPanelWarnsOnDeadProxy()
{
    pulse::ui::NetworkPage page;

    pulse::core::SystemSnapshot snapshot;
    snapshot.connectivity.proxyMode = pulse::core::ProxyMode::Manual;
    snapshot.connectivity.proxyServer = QStringLiteral("127.0.0.1:7897");
    snapshot.connectivity.proxyReachable = false;
    snapshot.connectivity.hasDefaultRoute = true;
    snapshot.connectivity.gatewayAddress = QStringLiteral("192.168.3.1");
    snapshot.connectivity.checkedAtMs = 1;
    page.setSnapshot(snapshot);

    auto *hint = page.findChild<QLabel *>(QStringLiteral("connHint"));
    QVERIFY(hint != nullptr);
    QCOMPARE(hint->property("level").toString(), QStringLiteral("danger"));
    QVERIFY2(hint->text().contains(QStringLiteral("代理软件可能未运行")),
             "代理端口不可达时要给出可执行的原因");

    bool hasProxyRow = false;
    for (const auto *label : page.findChildren<QLabel *>()) {
        if (label->text().contains(QStringLiteral("127.0.0.1:7897"))) {
            hasProxyRow = true;
        }
    }
    QVERIFY2(hasProxyRow, "面板应显示系统代理地址");
}

void TestPages::connPanelOkWhenProxyDisabled()
{
    pulse::ui::NetworkPage page;

    pulse::core::SystemSnapshot snapshot;
    snapshot.connectivity.proxyMode = pulse::core::ProxyMode::Disabled;
    snapshot.connectivity.hasDefaultRoute = true;
    snapshot.connectivity.gatewayAddress = QStringLiteral("192.168.3.1");
    snapshot.connectivity.checkedAtMs = 1;
    page.setSnapshot(snapshot);

    auto *hint = page.findChild<QLabel *>(QStringLiteral("connHint"));
    QVERIFY(hint != nullptr);
    QCOMPARE(hint->property("level").toString(), QStringLiteral("ok"));
    QVERIFY(hint->text().contains(QStringLiteral("网关正常")));
}

void TestPages::networkDiagnosisButtonOpensDialog()
{
    pulse::ui::NetworkPage page;
    auto *button = page.findChild<QPushButton *>(QStringLiteral("diagnosisButton"));
    QVERIFY(button != nullptr);
    QVERIFY(!button->isEnabled());   // 未注入控制器前禁用

    FakeDiagnosisController fake;
    page.setDiagnosisController(&fake);
    QVERIFY(button->isEnabled());

    button->click();
    auto *dialog = page.findChild<QWidget *>(QStringLiteral("diagnosisDialog"));
    QVERIFY(dialog != nullptr);
    const auto rows = dialog->findChildren<QWidget *>(QStringLiteral("diagnosisRow"));
    QCOMPARE(rows.size(), 6);
}

QTEST_MAIN(TestPages)
#include "tst_pages.moc"
