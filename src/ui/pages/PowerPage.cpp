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

QString stateText(const core::PowerInfo &power)
{
    if (!power.isBatteryPresent) {
        return QStringLiteral("No battery");
    }
    switch (power.chargeState) {
    case core::ChargeState::Charging: return QStringLiteral("Charging");
    case core::ChargeState::Discharging: return QStringLiteral("On battery");
    case core::ChargeState::Full: return QStringLiteral("Fully charged");
    case core::ChargeState::NotCharging:
        return power.isOnAcPower ? QStringLiteral("AC power") : QStringLiteral("Not charging");
    case core::ChargeState::Unknown: break;
    }
    return QStringLiteral("N/A");
}

QString capacityText(const core::Metric<quint64> &mwh)
{
    return mwh.value.has_value() ? QStringLiteral("%1 mWh").arg(*mwh.value) : QStringLiteral("N/A");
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

    m_a = new MetricTile(QStringLiteral("BATTERY LEVEL"), this);
    m_b = new MetricTile(QStringLiteral("POWER STATE"), this);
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

    auto *panel = new SectionPanel(QStringLiteral("BATTERY DETAILS"), this);
    m_table = new KeyValueTable(this);
    panel->setContent(m_table);
    outer->addWidget(panel);
    outer->addStretch(1);
}

void PowerPage::setSnapshot(const core::SystemSnapshot &snapshot)
{
    const core::PowerInfo &power = snapshot.power;

    m_table->clear();
    m_table->addRow(QStringLiteral("Batteries"), QString::number(power.batteryCount));
    m_table->addRow(QStringLiteral("Power source"), power.isOnAcPower ? QStringLiteral("AC") : QStringLiteral("Battery"));
    m_table->addRow(QStringLiteral("State"), stateText(power));
    m_table->addRow(QStringLiteral("Designed capacity"), capacityText(power.designedCapacityMWh));
    m_table->addRow(QStringLiteral("Full charged capacity"), capacityText(power.fullChargedCapacityMWh));
    m_table->addRow(QStringLiteral("Cycle count"),
                    power.cycleCount.value.has_value() ? QString::number(*power.cycleCount.value)
                                                       : QStringLiteral("N/A"));
    m_table->addRow(QStringLiteral("Current capacity"),
                    power.currentCapacityMWh.value.has_value()
                        ? QStringLiteral("%1 mWh").arg(QString::number(*power.currentCapacityMWh.value, 'f', 0))
                        : QStringLiteral("N/A"));
    m_table->addRow(QStringLiteral("Voltage"),
                    power.voltageV.value.has_value()
                        ? QStringLiteral("%1 V").arg(QString::number(*power.voltageV.value, 'f', 3))
                        : QStringLiteral("N/A"));
    m_table->addRow(QStringLiteral("Power (discharge +)"),
                    power.batteryPowerW.value.has_value()
                        ? QStringLiteral("%1 W").arg(QString::number(*power.batteryPowerW.value, 'f', 2))
                        : QStringLiteral("N/A"));
    m_table->addRow(QStringLiteral("Raw rate (driver sign)"),
                    power.rawRateMW.value.has_value()
                        ? QStringLiteral("%1 mW").arg(QString::number(*power.rawRateMW.value, 'f', 0))
                        : QStringLiteral("N/A"));

    if (!power.isBatteryPresent) {
        m_a->setText(QStringLiteral("N/A"));
        m_b->setText(QStringLiteral("No battery"));
        m_c->setText(QStringLiteral("N/A"));
        m_d->setText(QStringLiteral("N/A"));
        return;
    }

    m_a->setValue(power.batteryPercent, QStringLiteral("%"), 0, 0);
    m_b->setText(stateText(power));

    // AC 供电时属于"不适用"，显示 "—"，不当作采集失败
    if (power.isOnAcPower) {
        m_c->setText(QStringLiteral("—"));
    } else if (power.secondsRemaining.value.has_value()) {
        const qint64 seconds = *power.secondsRemaining.value;
        m_c->setText(QStringLiteral("%1h %2m").arg(seconds / 3600).arg((seconds % 3600) / 60));
    } else {
        m_c->setText(QStringLiteral("N/A"));
    }

    m_d->setValue(power.batteryHealthPercent, QStringLiteral("%"), 1, 0);
    m_chart->setSeries({});
}

} // namespace pulse::ui