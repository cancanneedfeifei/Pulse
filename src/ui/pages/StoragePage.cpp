#include "ui/pages/StoragePage.h"

#include <algorithm>

#include <QAbstractButton>
#include <QButtonGroup>
#include <QDateTime>
#include <QHBoxLayout>
#include <QPair>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include "core/model/SystemSnapshot.h"
#include "ui/widgets/KeyValueTable.h"
#include "ui/widgets/LineChart.h"
#include "ui/widgets/MetricTile.h"
#include "ui/theme/Theme.h"
#include "ui/widgets/PageHeader.h"
#include "ui/widgets/RangeSelector.h"
#include "ui/widgets/SectionPanel.h"
#include "ui/widgets/HardwareHero.h"

namespace pulse::ui {
namespace {

constexpr double kMb = 1024.0 * 1024.0;
constexpr double kGb = 1024.0 * 1024.0 * 1024.0;

QString gb(quint64 bytes)
{
    return QStringLiteral("%1 GB").arg(QString::number(static_cast<double>(bytes) / kGb, 'f', 0));
}

QString mediaText(core::MediaKind media)
{
    switch (media) {
    case core::MediaKind::Ssd: return QStringLiteral("SSD");
    case core::MediaKind::Hdd: return QStringLiteral("HDD");
    case core::MediaKind::Unknown: break;
    }
    return QStringLiteral("未知");
}

QString healthText(core::HealthState state)
{
    switch (state) {
    case core::HealthState::Good: return QStringLiteral("良好");
    case core::HealthState::Warning: return QStringLiteral("警告");
    case core::HealthState::Critical: return QStringLiteral("严重");
    case core::HealthState::Unknown: break;
    }
    return QStringLiteral("N/A");
}

QString storageDeviceType(core::MediaKind media, StorageVisualKind *visualKind)
{
    switch (media) {
    case core::MediaKind::Ssd:
        *visualKind = StorageVisualKind::Ssd;
        return QStringLiteral("SSD 存储设备结构示意");
    case core::MediaKind::Hdd:
        *visualKind = StorageVisualKind::Hdd;
        return QStringLiteral("机械硬盘结构示意");
    case core::MediaKind::Unknown: break;
    }
    *visualKind = StorageVisualKind::Generic;
    return QStringLiteral("存储设备结构示意");
}

core::Metric<double> asMegabytes(const core::Metric<double> &bytesPerSec)
{
    if (!bytesPerSec.value.has_value()) {
        return core::Metric<double>::unavailable(bytesPerSec.detail);
    }
    auto metric = core::Metric<double>::available(*bytesPerSec.value / kMb);
    metric.detail = bytesPerSec.detail;
    return metric;
}

QString rateText(const core::Metric<double> &bytesPerSec)
{
    if (!bytesPerSec.value.has_value()) {
        return QStringLiteral("N/A");
    }
    return QStringLiteral("%1 MB/s").arg(QString::number(*bytesPerSec.value / kMb, 'f', 1));
}

QString temperatureText(const core::PhysicalDiskInfo &disk)
{
    if (!disk.temperatureC.value.has_value()) {
        return QStringLiteral("N/A");
    }
    return QStringLiteral("%1 °C").arg(QString::number(*disk.temperatureC.value, 'f', 0));
}

bool volumeOnDisk(const core::VolumeInfo &volume, int diskIndex)
{
    return std::find(volume.diskIndices.begin(), volume.diskIndices.end(), diskIndex)
           != volume.diskIndices.end();
}

QString volumeText(const core::VolumeInfo &volume)
{
    QString text = QStringLiteral("%1 可用 / 共 %2").arg(gb(volume.freeBytes), gb(volume.totalBytes));
    if (volume.diskIndices.size() > 1) {
        text += QStringLiteral(" · 跨 %1 块盘").arg(volume.diskIndices.size());
    }
    return text;
}

QString volumeLabel(const core::VolumeInfo &volume)
{
    return volume.label.isEmpty() ? QStringLiteral("卷 %1").arg(volume.mountPoint)
                                  : QStringLiteral("卷 %1 · %2").arg(volume.mountPoint, volume.label);
}

} // namespace

StoragePage::StoragePage(QWidget *parent)
    : Page(parent)
{
    setObjectName(QStringLiteral("storagePage"));

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(16);

    outer->addWidget(new PageHeader(QStringLiteral("存储"), this));

    // 多磁盘选择器：单盘时隐藏（与 GPU 页一致）
    m_selectorHost = new QWidget(this);
    m_selectorHost->setObjectName(QStringLiteral("storageSelector"));
    m_selectorLayout = new QHBoxLayout(m_selectorHost);
    m_selectorLayout->setContentsMargins(0, 0, 0, 0);
    m_selectorLayout->setSpacing(8);
    m_selectorHost->setVisible(false);

    m_selectorGroup = new QButtonGroup(this);
    m_selectorGroup->setExclusive(true);
    connect(m_selectorGroup, &QButtonGroup::idClicked, this, [this](int id) {
        if (id < 0 || id >= m_selectorKeys.size()) {
            return;
        }
        m_selectedKey = m_selectorKeys.at(id);
        render();
        renderChart();
    });
    outer->addWidget(m_selectorHost);

    m_hero = new HardwareHero(HardwareKind::Storage, this);
    outer->addWidget(m_hero);

    m_a = new MetricTile(QStringLiteral("温度"), this);
    m_b = new MetricTile(QStringLiteral("读取"), this);
    m_c = new MetricTile(QStringLiteral("写入"), this);
    m_d = new MetricTile(QStringLiteral("健康度"), this);
    auto *row = new QHBoxLayout();
    row->setSpacing(32);
    row->addWidget(m_a);
    row->addWidget(m_b);
    row->addWidget(m_c);
    row->addWidget(m_d);
    row->addStretch(1);
    outer->addLayout(row);

    m_range = new RangeSelector(this);
    connect(m_range, &RangeSelector::rangeChanged, this, [this](int seconds) {
        m_rangeSeconds = seconds;
        renderChart();
    });
    outer->addWidget(m_range);

    auto *chartPanel = new SectionPanel(QStringLiteral("选中磁盘的读写历史"), this);
    m_chart = new LineChart(this);
    m_chart->setMode(ChartMode::Axis);
    m_chart->setRange(0.0, 500.0);
    m_chart->setMinimumHeight(160);
    m_chart->setUnitSuffix(QStringLiteral("MB/s"));
    chartPanel->setContent(m_chart);
    outer->addWidget(chartPanel);

    auto *panel = new SectionPanel(QStringLiteral("磁盘与卷"), this);
    m_table = new KeyValueTable(this);
    panel->setContent(m_table);
    outer->addWidget(panel);
    outer->addStretch(1);
}

QString StoragePage::diskKey(const core::PhysicalDiskInfo &disk)
{
    // PhysicalDiskN 的 N 在一次系统运行内稳定；型号用于识别盘被替换。
    return QStringLiteral("%1:%2").arg(disk.index).arg(disk.model);
}

void StoragePage::setSnapshot(const core::SystemSnapshot &snapshot)
{
    m_snapshot = snapshot;
    rebuildSelector(m_snapshot.physicalDisks);
    render();
}

void StoragePage::rebuildSelector(const std::vector<core::PhysicalDiskInfo> &disks)
{
    QStringList keys;
    keys.reserve(static_cast<int>(disks.size()));
    for (const auto &disk : disks) {
        keys.append(diskKey(disk));
    }

    m_selectorHost->setVisible(disks.size() > 1);
    if (keys == m_selectorKeys) {
        return;   // 磁盘集合未变，无需重建按钮
    }

    const auto buttons = m_selectorGroup->buttons();
    for (QAbstractButton *button : buttons) {
        m_selectorGroup->removeButton(button);
        delete button;
    }
    while (QLayoutItem *item = m_selectorLayout->takeAt(0)) {
        delete item;
    }

    m_selectorKeys = keys;
    for (int i = 0; i < static_cast<int>(disks.size()); ++i) {
        const auto &disk = disks.at(static_cast<size_t>(i));
        auto *button = new QPushButton(
            disk.model.isEmpty() ? QStringLiteral("磁盘 %1").arg(disk.index)
                                 : QStringLiteral("磁盘 %1 · %2").arg(disk.index).arg(disk.model),
            m_selectorHost);
        button->setObjectName(QStringLiteral("storageSelectorButton"));
        button->setCheckable(true);
        button->setCursor(Qt::PointingHandCursor);
        m_selectorGroup->addButton(button, i);
        m_selectorLayout->addWidget(button);
    }
    m_selectorLayout->addStretch(1);
}

const core::PhysicalDiskInfo *StoragePage::resolveSelected()
{
    const auto &disks = m_snapshot.physicalDisks;
    if (disks.empty()) {
        m_selectedKey.clear();
        m_selectedDiskIndex = -1;
        return nullptr;
    }

    if (!m_selectedKey.isEmpty()) {
        for (const auto &disk : disks) {
            if (diskKey(disk) == m_selectedKey) {
                m_selectedDiskIndex = disk.index;
                return &disk;
            }
        }
    }

    // 选中磁盘消失：回退第一块（采样按 PhysicalDiskN 升序）
    m_selectedKey = diskKey(disks.front());
    m_selectedDiskIndex = disks.front().index;
    return &disks.front();
}

void StoragePage::render()
{
    const core::PhysicalDiskInfo *selected = resolveSelected();

    // 同步选择器选中态（阻断信号，避免重入 render）
    const auto buttons = m_selectorGroup->buttons();
    for (QAbstractButton *button : buttons) {
        const int id = m_selectorGroup->id(button);
        if (id < 0 || id >= m_selectorKeys.size()) {
            continue;
        }
        QSignalBlocker blocker(button);
        button->setChecked(m_selectorKeys.at(id) == m_selectedKey);
    }

    // 表格每秒刷新。必须整批 setRows（原地复用行控件）：先 clear 再逐行 addRow
    // 会让页面高度瞬间塌陷，外层滚动区据此把滚动条夹回上方。
    QList<QPair<QString, QString>> rows;
    rows.append({QStringLiteral("磁盘数量"), QString::number(m_snapshot.physicalDisks.size())});

    if (selected == nullptr) {
        m_table->setRows(rows);
        m_hero->setSummary(QStringLiteral("未检测到物理磁盘"), QStringLiteral("存储数据不可用"));
        m_hero->visual()->setStorageKind(StorageVisualKind::Generic);
        m_hero->setActivity(core::Metric<double>::unavailable());
        const core::Metric<double> missing = core::Metric<double>::unavailable(QStringLiteral("无磁盘"));
        m_a->setValue(missing, QString(), 0);
        m_b->setValue(missing, QString(), 0);
        m_c->setValue(missing, QString(), 0);
        m_d->setText(QStringLiteral("N/A"));
        return;
    }

    StorageVisualKind visualKind = StorageVisualKind::Generic;
    const QString deviceType = storageDeviceType(selected->media, &visualKind);
    m_hero->setSummary(selected->model.isEmpty() ? QStringLiteral("磁盘型号 N/A") : selected->model,
                       QStringLiteral("%1 · %2")
                           .arg(selected->busType.isEmpty() ? QStringLiteral("总线 N/A") : selected->busType,
                                deviceType));
    m_hero->visual()->setStorageKind(visualKind);
    m_hero->setActivity(core::Metric<double>::unavailable());

    m_a->setValue(selected->temperatureC, QStringLiteral("°C"), 0, selected->temperatureSampledAtMs);
    m_b->setValue(asMegabytes(selected->readBytesPerSec), QStringLiteral("MB/s"), 1);
    m_c->setValue(asMegabytes(selected->writeBytesPerSec), QStringLiteral("MB/s"), 1);
    m_d->setText(healthText(selected->health.state));

    rows.append({QStringLiteral("型号"),
                 selected->model.isEmpty() ? QStringLiteral("N/A") : selected->model});
    rows.append({QStringLiteral("总线"),
                 selected->busType.isEmpty() ? QStringLiteral("N/A") : selected->busType});
    rows.append({QStringLiteral("介质"), mediaText(selected->media)});
    rows.append({QStringLiteral("容量"),
                 selected->totalBytes > 0 ? gb(selected->totalBytes) : QStringLiteral("N/A")});
    rows.append({QStringLiteral("温度"), temperatureText(*selected)});
    rows.append({QStringLiteral("健康度"), healthText(selected->health.state)});
    rows.append({QStringLiteral("读取"), rateText(selected->readBytesPerSec)});
    rows.append({QStringLiteral("写入"), rateText(selected->writeBytesPerSec)});

    int volumeCount = 0;
    for (const auto &volume : m_snapshot.volumes) {
        if (!volumeOnDisk(volume, selected->index)) {
            continue;
        }
        rows.append({volumeLabel(volume), volumeText(volume)});
        ++volumeCount;
    }
    if (volumeCount == 0) {
        rows.append({QStringLiteral("卷"), QStringLiteral("N/A（该磁盘上没有已挂载的卷）")});
    }

    m_table->setRows(rows);
}

void StoragePage::applyHistory(const core::HistorySnapshot &history)
{
    m_history = history;
    renderChart();
}

void StoragePage::renderChart()
{
    const core::DiskHistoryEntry *entry = m_history.disk(m_selectedDiskIndex);
    if (entry == nullptr || entry->read.isEmpty()) {
        m_chart->setTimeSpanSeconds(m_rangeSeconds);
        m_chart->setSeries({});
        return;
    }

    const qint64 now = entry->read.timestampsMs.back();
    const auto read = entry->read.window(now, static_cast<qint64>(m_rangeSeconds) * 1000);
    const auto write = entry->write.window(now, static_cast<qint64>(m_rangeSeconds) * 1000);

    std::vector<std::optional<double>> readMb(read.values.size());
    std::vector<std::optional<double>> writeMb(write.values.size());
    double peak = 0.0;

    for (std::size_t i = 0; i < read.values.size(); ++i) {
        if (read.values.at(i).has_value()) {
            readMb[i] = *read.values.at(i) / kMb;
            peak = std::max(peak, *readMb[i]);
        }
    }
    for (std::size_t i = 0; i < write.values.size(); ++i) {
        if (write.values.at(i).has_value()) {
            writeMb[i] = *write.values.at(i) / kMb;
            peak = std::max(peak, *writeMb[i]);
        }
    }

    m_chart->setTimeSpanSeconds(m_rangeSeconds);
    m_chart->setUnitSuffix(QStringLiteral("MB/s"));
    m_chart->setRange(0.0, std::max(1.0, peak * 1.2));
    m_chart->setSeries({Series{theme::colors().cyan, QStringLiteral("读"), readMb},
                        Series{theme::colors().purple, QStringLiteral("写"), writeMb}});
}

void StoragePage::setChartRangeSeconds(int seconds)
{
    m_rangeSeconds = seconds;
    if (m_range != nullptr) {
        m_range->setRangeSeconds(seconds);
    }
    renderChart();
}
} // namespace pulse::ui
