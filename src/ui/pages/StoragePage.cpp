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
    m_table->addRow(QStringLiteral("Count"), QString::number(snapshot.drives.size()));

    double totalUsed = 0.0;
    double totalSize = 0.0;
    for (const auto &drive : snapshot.drives) {
        if (drive.usedBytes.value.has_value()) {
            totalUsed += static_cast<double>(*drive.usedBytes.value);
        }
        if (drive.totalBytes.value.has_value()) {
            totalSize += static_cast<double>(*drive.totalBytes.value);
        }
        m_table->addRow(drive.model.isEmpty() ? QStringLiteral("Drive") : drive.model,
                        QStringLiteral("%1 / %2 · %3")
                            .arg(drive.usedBytes.value.has_value() ? gb(*drive.usedBytes.value) : QStringLiteral("N/A"),
                                 drive.totalBytes.value.has_value() ? gb(*drive.totalBytes.value) : QStringLiteral("N/A"),
                                 drive.mediaType.isEmpty() ? QStringLiteral("N/A") : drive.mediaType));
    }

    if (totalSize > 0.0) {
        m_a->setValue(core::Metric<double>::available(totalUsed / totalSize * 100.0), QStringLiteral("%"), 0);
    } else {
        m_a->setValue(core::Metric<double>::unavailable(), QString(), 0);
    }

    m_b->setValue(snapshot.drives.empty() ? core::Metric<double>::unavailable() : snapshot.drives.front().readBytesPerSec, QStringLiteral("MB/s"), 1);
    m_c->setValue(snapshot.drives.empty() ? core::Metric<double>::unavailable() : snapshot.drives.front().writeBytesPerSec, QStringLiteral("MB/s"), 1);
    m_d->setValue(core::Metric<double>::available(static_cast<double>(snapshot.drives.size())), QString(), 0);
}

} // namespace pulse::ui
