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
QString gb(quint64 bytes)
{
    return QStringLiteral("%1 GB").arg(QString::number(static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0), 'f', 0));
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
} // namespace

StoragePage::StoragePage(QWidget *parent)
    : Page(parent)
{
    setObjectName(QStringLiteral("storagePage"));

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(16);

    outer->addWidget(new PageHeader(QStringLiteral("STORAGE"), this));

    m_a = new MetricTile(QStringLiteral("SYSTEM DRIVE USAGE"), this);
    m_b = new MetricTile(QStringLiteral("READ"), this);
    m_c = new MetricTile(QStringLiteral("WRITE"), this);
    m_d = new MetricTile(QStringLiteral("DRIVES"), this);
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

    auto *panel = new SectionPanel(QStringLiteral("DRIVES"), this);
    m_table = new KeyValueTable(this);
    panel->setContent(m_table);
    outer->addWidget(panel);
    outer->addStretch(1);
}

void StoragePage::setSnapshot(const core::SystemSnapshot &snapshot)
{
    m_table->clear();
    m_table->addRow(QStringLiteral("Disks"), QString::number(snapshot.physicalDisks.size()));
    m_table->addRow(QStringLiteral("Volumes"), QString::number(snapshot.volumes.size()));

    for (const auto &disk : snapshot.physicalDisks) {
        const QString temp = disk.temperatureC.value.has_value()
                                 ? QStringLiteral("%1 °C").arg(QString::number(*disk.temperatureC.value, 'f', 0))
                                 : QStringLiteral("temp N/A");
        m_table->addRow(QStringLiteral("Disk %1 · %2")
                            .arg(disk.index)
                            .arg(disk.model.isEmpty() ? QStringLiteral("Unknown") : disk.model),
                        QStringLiteral("%1 · %2 · %3")
                            .arg(disk.totalBytes > 0 ? gb(disk.totalBytes) : QStringLiteral("N/A"),
                                 disk.busType.isEmpty() ? QStringLiteral("N/A") : disk.busType,
                                 QStringLiteral("%1 · %2").arg(mediaText(disk.media), healthText(disk.health.state))));
    }

    for (const auto &volume : snapshot.volumes) {
        const QString spanned = volume.diskIndices.size() > 1
                                    ? QStringLiteral(" · spans %1 disks").arg(volume.diskIndices.size())
                                    : QString();
        m_table->addRow(QStringLiteral("Volume %1").arg(volume.mountPoint),
                        QStringLiteral("%1 free of %2%3")
                            .arg(gb(volume.freeBytes), gb(volume.totalBytes), spanned));
    }

    // 系统盘使用率：优先 C:，否则取第一个卷；跨盘卷不参与
    const core::VolumeInfo *systemVolume = nullptr;
    for (const auto &volume : snapshot.volumes) {
        if (volume.diskIndices.size() > 1) {
            continue;
        }
        if (systemVolume == nullptr) {
            systemVolume = &volume;
        }
        if (volume.mountPoint.startsWith(QStringLiteral("C:"), Qt::CaseInsensitive)) {
            systemVolume = &volume;
            break;
        }
    }

    if (systemVolume != nullptr && systemVolume->totalBytes > 0) {
        const double used = static_cast<double>(systemVolume->totalBytes - systemVolume->freeBytes);
        const double total = static_cast<double>(systemVolume->totalBytes);
        m_a->setValue(core::Metric<double>::available(used / total * 100.0), QStringLiteral("%"), 0);
    } else {
        m_a->setValue(core::Metric<double>::unavailable(QStringLiteral("volume usage unavailable")), QString(), 0);
    }

    const core::PhysicalDiskInfo *firstDisk =
        snapshot.physicalDisks.empty() ? nullptr : &snapshot.physicalDisks.front();
    m_b->setValue(firstDisk != nullptr ? firstDisk->readBytesPerSec
                                       : core::Metric<double>::unavailable(QStringLiteral("no disk")),
                  QStringLiteral("MB/s"), 1);
    m_c->setValue(firstDisk != nullptr ? firstDisk->writeBytesPerSec
                                       : core::Metric<double>::unavailable(QStringLiteral("no disk")),
                  QStringLiteral("MB/s"), 1);
    m_d->setValue(core::Metric<double>::available(static_cast<double>(snapshot.physicalDisks.size())), QString(), 0);
}

} // namespace pulse::ui
