#include "ui/pages/StoragePage.h"

#include <algorithm>

#include <QDateTime>
#include <QHBoxLayout>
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

core::Metric<double> asMegabytes(const core::Metric<double> &bytesPerSec)
{
    if (!bytesPerSec.value.has_value()) {
        return core::Metric<double>::unavailable(bytesPerSec.detail);
    }
    auto metric = core::Metric<double>::available(*bytesPerSec.value / kMb);
    metric.detail = bytesPerSec.detail;
    return metric;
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

    m_chart = new LineChart(this);
    m_chart->setMode(ChartMode::Axis);
    m_chart->setRange(0.0, 500.0);
    m_chart->setMinimumHeight(160);
    m_chart->setUnitSuffix(QStringLiteral("MB/s"));
    outer->addWidget(m_chart);

    auto *panel = new SectionPanel(QStringLiteral("磁盘与卷"), this);
    m_table = new KeyValueTable(this);
    panel->setContent(m_table);
    outer->addWidget(panel);
    outer->addStretch(1);
}

void StoragePage::setSnapshot(const core::SystemSnapshot &snapshot)
{
    m_table->clear();
    if (snapshot.physicalDisks.size() == 1) {
        const auto &disk = snapshot.physicalDisks.front();
        QString deviceType = QStringLiteral("存储设备结构示意");
        auto visualKind = StorageVisualKind::Generic;
        switch (disk.media) {
        case core::MediaKind::Ssd:
            deviceType = QStringLiteral("SSD 存储设备结构示意");
            visualKind = StorageVisualKind::Ssd;
            break;
        case core::MediaKind::Hdd:
            deviceType = QStringLiteral("机械硬盘结构示意");
            visualKind = StorageVisualKind::Hdd;
            break;
        case core::MediaKind::Unknown:
            break;
        }
        m_hero->setSummary(disk.model.isEmpty() ? QStringLiteral("磁盘型号 N/A") : disk.model,
                           QStringLiteral("%1 · %2")
                               .arg(disk.busType.isEmpty() ? QStringLiteral("总线 N/A") : disk.busType,
                                    deviceType));
        m_hero->visual()->setStorageKind(visualKind);
    } else {
        const QString driveCount = snapshot.physicalDisks.empty()
                                       ? QStringLiteral("未检测到物理磁盘")
                                       : QStringLiteral("%1 块物理磁盘").arg(snapshot.physicalDisks.size());
        m_hero->setSummary(driveCount, QStringLiteral("存储设备结构示意 · 明细按磁盘与卷列出"));
        m_hero->visual()->setStorageKind(StorageVisualKind::Generic);
    }
    m_hero->setActivity(core::Metric<double>::unavailable());
    m_table->addRow(QStringLiteral("磁盘数量"), QString::number(snapshot.physicalDisks.size()));

    for (const auto &disk : snapshot.physicalDisks) {
        const QString temp = disk.temperatureC.value.has_value()
                                 ? QStringLiteral("%1 °C").arg(QString::number(*disk.temperatureC.value, 'f', 0))
                                 : QStringLiteral("温度 N/A");
        const QString health = disk.health.state == core::HealthState::Unknown
                                   ? QStringLiteral("健康度 N/A")
                                   : healthText(disk.health.state);
        m_table->addRow(QStringLiteral("磁盘 %1 · %2")
                            .arg(disk.index)
                            .arg(disk.model.isEmpty() ? QStringLiteral("未知") : disk.model),
                        QStringLiteral("%1 · %2 · %3 · %4 · %5")
                            .arg(disk.totalBytes > 0 ? gb(disk.totalBytes) : QStringLiteral("N/A"),
                                 disk.busType.isEmpty() ? QStringLiteral("N/A") : disk.busType,
                                 mediaText(disk.media), temp, health));
    }

    for (const auto &volume : snapshot.volumes) {
        const QString spanned = volume.diskIndices.size() > 1
                                    ? QStringLiteral(" · 跨 %1 块盘").arg(volume.diskIndices.size())
                                    : QString();
        m_table->addRow(QStringLiteral("卷 %1%2")
                            .arg(volume.mountPoint,
                                 volume.label.isEmpty() ? QString() : QStringLiteral(" · ") + volume.label),
                        QStringLiteral("%1 可用 / 共 %2%3")
                            .arg(gb(volume.freeBytes), gb(volume.totalBytes), spanned));
    }

    const core::PhysicalDiskInfo *primary =
        snapshot.physicalDisks.empty() ? nullptr : &snapshot.physicalDisks.front();

    if (primary != nullptr) {
        m_a->setValue(primary->temperatureC, QStringLiteral("°C"), 0, primary->temperatureSampledAtMs);
        m_b->setValue(asMegabytes(primary->readBytesPerSec), QStringLiteral("MB/s"), 1);
        m_c->setValue(asMegabytes(primary->writeBytesPerSec), QStringLiteral("MB/s"), 1);
        m_d->setText(primary->health.state == core::HealthState::Unknown
                         ? QStringLiteral("N/A")
                         : healthText(primary->health.state));
    } else {
        const core::Metric<double> missing = core::Metric<double>::unavailable(QStringLiteral("无磁盘"));
        m_a->setValue(missing, QString(), 0);
        m_b->setValue(missing, QString(), 0);
        m_c->setValue(missing, QString(), 0);
        m_d->setText(QStringLiteral("N/A"));
    }
}

void StoragePage::applyHistory(const core::HistorySnapshot &history)
{
    m_history = history;
    renderChart();
}

void StoragePage::renderChart()
{
    constexpr double kMb = 1024.0 * 1024.0;

    if (m_history.diskRead.isEmpty()) {
        m_chart->setTimeSpanSeconds(m_rangeSeconds);
        m_chart->setSeries({});
        return;
    }

    const qint64 now = m_history.diskRead.timestampsMs.back();
    const auto read = m_history.diskRead.window(now, static_cast<qint64>(m_rangeSeconds) * 1000);
    const auto write = m_history.diskWrite.window(now, static_cast<qint64>(m_rangeSeconds) * 1000);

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
    m_chart->setSeries({Series{theme::colors().cyan, readMb}, Series{theme::colors().purple, writeMb}});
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
