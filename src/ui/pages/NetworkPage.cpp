#include "ui/pages/NetworkPage.h"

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
QString rate(double bytesPerSecond)
{
    return QStringLiteral("%1 MB/s").arg(QString::number(bytesPerSecond / (1024.0 * 1024.0), 'f', 1));
}
QString gb(quint64 bytes)
{
    return QStringLiteral("%1 GB").arg(QString::number(static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0), 'f', 1));
}
} // namespace

NetworkPage::NetworkPage(QWidget *parent)
    : Page(parent)
{
    setObjectName(QStringLiteral("networkPage"));

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(16);

    outer->addWidget(new PageHeader(QStringLiteral("NETWORK"), this));

    m_a = new MetricTile(QStringLiteral("DOWNLOAD"), this);
    m_b = new MetricTile(QStringLiteral("UPLOAD"), this);
    m_c = new MetricTile(QStringLiteral("TOTAL RX"), this);
    m_d = new MetricTile(QStringLiteral("TOTAL TX"), this);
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
    m_chart->setRange(0.0, 200.0);
    m_chart->setMinimumHeight(180);
    outer->addWidget(m_chart);

    auto *panel = new SectionPanel(QStringLiteral("ADAPTERS"), this);
    m_table = new KeyValueTable(this);
    panel->setContent(m_table);
    outer->addWidget(panel);
    outer->addStretch(1);
}

void NetworkPage::setSnapshot(const core::SystemSnapshot &snapshot)
{
    m_table->clear();
    for (const auto &nic : snapshot.network) {
        m_table->addRow(nic.name.isEmpty() ? QStringLiteral("Adapter") : nic.name,
                        QStringLiteral("%1 · %2")
                            .arg(nic.type.isEmpty() ? QStringLiteral("N/A") : nic.type,
                                 nic.isUp ? QStringLiteral("Connected") : QStringLiteral("Disconnected")));
    }
    if (snapshot.network.empty()) {
        m_table->addRow(QStringLiteral("Adapters"), QStringLiteral("N/A"));
    }

    if (snapshot.network.empty()) {
        m_a->setValue(core::Metric<double>::unavailable(), QString(), 0);
        m_b->setValue(core::Metric<double>::unavailable(), QString(), 0);
        m_c->setValue(core::Metric<double>::unavailable(), QString(), 0);
        m_d->setValue(core::Metric<double>::unavailable(), QString(), 0);
        m_chart->setSeries({});
        return;
    }

    const auto &nic = snapshot.network.front();
    m_a->setValue(nic.rxBytesPerSec.value.has_value() ? core::Metric<double>::available(*nic.rxBytesPerSec.value / (1024.0 * 1024.0)) : core::Metric<double>::unavailable(), QStringLiteral("MB/s"), 1);
    m_b->setValue(nic.txBytesPerSec.value.has_value() ? core::Metric<double>::available(*nic.txBytesPerSec.value / (1024.0 * 1024.0)) : core::Metric<double>::unavailable(), QStringLiteral("MB/s"), 1);
    m_c->setValue(core::Metric<double>::unavailable(), QString(), 0);
    m_d->setValue(core::Metric<double>::unavailable(), QString(), 0);
    Q_UNUSED(rate);
    Q_UNUSED(gb);
}

} // namespace pulse::ui
