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

constexpr double kMb = 1024.0 * 1024.0;
constexpr double kGb = 1024.0 * 1024.0 * 1024.0;

QString mb(double bytesPerSec)
{
    return QStringLiteral("%1 MB/s").arg(QString::number(bytesPerSec / kMb, 'f', 1));
}

QString gb(quint64 bytes)
{
    return QStringLiteral("%1 GB").arg(QString::number(static_cast<double>(bytes) / kGb, 'f', 2));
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
    m_c = new MetricTile(QStringLiteral("SESSION RX"), this);
    m_d = new MetricTile(QStringLiteral("SESSION TX"), this);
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

    auto *panel = new SectionPanel(QStringLiteral("ADAPTERS (physical only)"), this);
    m_table = new KeyValueTable(this);
    panel->setContent(m_table);
    outer->addWidget(panel);
    outer->addStretch(1);
}

void NetworkPage::setSnapshot(const core::SystemSnapshot &snapshot)
{
    m_table->clear();

    double rxSum = 0.0;
    double txSum = 0.0;
    quint64 rxSession = 0;
    quint64 txSession = 0;
    int withRates = 0;

    for (const auto &nic : snapshot.network) {
        const QString link = nic.linkSpeedBps > 0
                                 ? QStringLiteral("%1 Gbps").arg(QString::number(static_cast<double>(nic.linkSpeedBps) / 1e9, 'f', 1))
                                 : QStringLiteral("link N/A");
        const QString rx = nic.rxBytesPerSec.value.has_value() ? mb(*nic.rxBytesPerSec.value) : QStringLiteral("N/A");
        const QString tx = nic.txBytesPerSec.value.has_value() ? mb(*nic.txBytesPerSec.value) : QStringLiteral("N/A");
        const QString session = QStringLiteral("Σ %1 / %2")
                                    .arg(gb(nic.totalRxBytes.value.value_or(0)),
                                         gb(nic.totalTxBytes.value.value_or(0)));

        m_table->addRow(QStringLiteral("%1 · %2").arg(nic.name, nic.type),
                        QStringLiteral("↓ %1 · ↑ %2 · %3 · %4").arg(rx, tx, session, link));

        if (nic.rxBytesPerSec.value.has_value()) {
            rxSum += *nic.rxBytesPerSec.value;
            ++withRates;
        }
        if (nic.txBytesPerSec.value.has_value()) {
            txSum += *nic.txBytesPerSec.value;
        }
        rxSession += nic.totalRxBytes.value.value_or(0);
        txSession += nic.totalTxBytes.value.value_or(0);
    }

    if (snapshot.network.empty()) {
        m_table->addRow(QStringLiteral("Adapters"), QStringLiteral("no physical adapter up"));
    }

    if (withRates > 0) {
        m_a->setValue(core::Metric<double>::available(rxSum / kMb), QStringLiteral("MB/s"), 1);
        m_b->setValue(core::Metric<double>::available(txSum / kMb), QStringLiteral("MB/s"), 1);
    } else {
        m_a->setValue(core::Metric<double>::unavailable(QStringLiteral("no rate yet (first sample)")), QString(), 0);
        m_b->setValue(core::Metric<double>::unavailable(QStringLiteral("no rate yet (first sample)")), QString(), 0);
    }

    m_c->setValue(core::Metric<double>::available(static_cast<double>(rxSession) / kGb), QStringLiteral("GB"), 2);
    m_d->setValue(core::Metric<double>::available(static_cast<double>(txSession) / kGb), QStringLiteral("GB"), 2);
    m_chart->setSeries({});
}

} // namespace pulse::ui