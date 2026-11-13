#include "ui/pages/StoragePage.h"

#include <QHBoxLayout>
#include <QVBoxLayout>

#include "core/model/SystemSnapshot.h"
#include "ui/widgets/KeyValueTable.h"
#include "ui/widgets/LineChart.h"
#include "ui/widgets/MetricTile.h"
#include "ui/widgets/PageHeader.h"
#include "ui/widgets/SectionPanel.h"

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
    return QStringLiteral("Unknown");
}

QString healthText(core::HealthState state)
{
    switch (state) {
    case core::HealthState::Good: return QStringLiteral("Healthy");
    case core::HealthState::Warning: return QStringLiteral("Warning");
    case core::HealthState::Critical: return QStringLiteral("Critical");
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

    outer->addWidget(new PageHeader(QStringLiteral("STORAGE"), this));

    m_a = new MetricTile(QStringLiteral("TEMPERATURE"), this);
    m_b = new MetricTile(QStringLiteral("READ"), this);
    m_c = new MetricTile(QStringLiteral("WRITE"), this);
    m_d = new MetricTile(QStringLiteral("HEALTH"), this);
    auto *row = new QHBoxLayout();
    row->setSpacing(32);
    row->addWidget(m_a);
    row->addWidget(m_b);
    row->addWidget(m_c);
    row->addWidget(m_d);
    row->addStretch(1);
    outer->addLayout(row);

    m_chart = new LineChart(this);
    m_chart->setMode(ChartMode::Axis);
    m_chart->setRange(0.0, 500.0);
    m_chart->setMinimumHeight(160);
    outer->addWidget(m_chart);

    auto *panel = new SectionPanel(QStringLiteral("DISKS & VOLUMES"), this);
    m_table = new KeyValueTable(this);
    panel->setContent(m_table);
    outer->addWidget(panel);
    outer->addStretch(1);
}

void StoragePage::setSnapshot(const core::SystemSnapshot &snapshot)
{
    m_table->clear();
    m_table->addRow(QStringLiteral("Disks"), QString::number(snapshot.physicalDisks.size()));

    for (const auto &disk : snapshot.physicalDisks) {
        const QString temp = disk.temperatureC.value.has_value()
                                 ? QStringLiteral("%1 °C").arg(QString::number(*disk.temperatureC.value, 'f', 0))
                                 : QStringLiteral("temp N/A");
        const QString health = disk.health.state == core::HealthState::Unknown
                                   ? QStringLiteral("health N/A")
                                   : healthText(disk.health.state);
        m_table->addRow(QStringLiteral("Disk %1 · %2")
                            .arg(disk.index)
                            .arg(disk.model.isEmpty() ? QStringLiteral("Unknown") : disk.model),
                        QStringLiteral("%1 · %2 · %3 · %4 · %5")
                            .arg(disk.totalBytes > 0 ? gb(disk.totalBytes) : QStringLiteral("N/A"),
                                 disk.busType.isEmpty() ? QStringLiteral("N/A") : disk.busType,
                                 mediaText(disk.media), temp, health));
    }

    for (const auto &volume : snapshot.volumes) {
        const QString spanned = volume.diskIndices.size() > 1
                                    ? QStringLiteral(" · spans %1 disks").arg(volume.diskIndices.size())
                                    : QString();
        m_table->addRow(QStringLiteral("Volume %1%2")
                            .arg(volume.mountPoint,
                                 volume.label.isEmpty() ? QString() : QStringLiteral(" · ") + volume.label),
                        QStringLiteral("%1 free of %2%3")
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
        const core::Metric<double> missing = core::Metric<double>::unavailable(QStringLiteral("no disk"));
        m_a->setValue(missing, QString(), 0);
        m_b->setValue(missing, QString(), 0);
        m_c->setValue(missing, QString(), 0);
        m_d->setText(QStringLiteral("N/A"));
    }
}

} // namespace pulse::ui