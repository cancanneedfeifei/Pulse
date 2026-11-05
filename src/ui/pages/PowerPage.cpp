#include "ui/pages/PowerPage.h"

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
QString chargeStateText(core::ChargeState state)
{
    switch (state) {
    case core::ChargeState::Charging: return QStringLiteral("Charging");
    case core::ChargeState::Discharging: return QStringLiteral("Discharging");
    case core::ChargeState::Full: return QStringLiteral("Full");
    case core::ChargeState::NotCharging: return QStringLiteral("Not charging");
    case core::ChargeState::Unknown: break;
    }
    return QStringLiteral("N/A");
}
} // namespace

PowerPage::PowerPage(QWidget *parent)
    : Page(parent)
{
    setObjectName(QStringLiteral("powerPage"));

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(16);

    outer->addWidget(new PageHeader(QStringLiteral("POWER"), this));

    m_a = new MetricTile(QStringLiteral("BATTERY"), this);
    m_b = new MetricTile(QStringLiteral("STATE"), this);
    m_c = new MetricTile(QStringLiteral("REMAINING"), this);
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
    m_chart->setRange(0.0, 100.0);
    m_chart->setMinimumHeight(160);
    outer->addWidget(m_chart);

    auto *panel = new SectionPanel(QStringLiteral("BATTERY"), this);
    m_table = new KeyValueTable(this);
    panel->setContent(m_table);
    outer->addWidget(panel);
    outer->addStretch(1);
}

void PowerPage::setSnapshot(const core::SystemSnapshot &snapshot)
{
    const auto &power = snapshot.power;

    m_table->clear();
    m_table->addRow(QStringLiteral("Battery present"), power.isBatteryPresent ? QStringLiteral("Yes") : QStringLiteral("No"));
    m_table->addRow(QStringLiteral("Power source"), power.isOnAcPower ? QStringLiteral("AC") : QStringLiteral("Battery"));
    m_table->addRow(QStringLiteral("Charge state"), chargeStateText(power.chargeState));
    m_table->addRow(QStringLiteral("Health"), power.batteryHealthPercent.value.has_value()
                        ? QStringLiteral("%1 %").arg(QString::number(*power.batteryHealthPercent.value, 'f', 0))
                        : QStringLiteral("N/A"));

    if (!power.isBatteryPresent) {
        m_a->setValue(core::Metric<double>::unavailable(), QString(), 0);
        m_b->setValue(core::Metric<double>::unavailable(), QString(), 0);
        m_c->setValue(core::Metric<double>::unavailable(), QString(), 0);
        m_d->setValue(core::Metric<double>::unavailable(), QString(), 0);
        m_chart->setSeries({});
        return;
    }

    m_a->setValue(power.batteryPercent, QStringLiteral("%"), 0);
    m_b->setText(chargeStateText(power.chargeState));
    m_c->setValue(core::Metric<double>::unavailable(), QString(), 0);
    m_d->setValue(power.batteryHealthPercent, QStringLiteral("%"), 0);
    m_chart->setSeries({});

    m_table->addRow(QStringLiteral("State"), chargeStateText(power.chargeState));
}

} // namespace pulse::ui

