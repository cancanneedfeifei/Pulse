#include "ui/pages/PowerPage.h"

#include <QHBoxLayout>
#include <QVBoxLayout>

#include "core/model/SystemSnapshot.h"
#include "ui/widgets/KeyValueTable.h"
#include "ui/widgets/LineChart.h"
#include "ui/widgets/MetricTile.h"
#include "ui/widgets/PageHeader.h"
#include "ui/widgets/SectionPanel.h"
#include "ui/widgets/HardwareHero.h"

namespace pulse::ui {
namespace {

QString stateText(const core::PowerInfo &power)
{
    if (!power.isBatteryPresent) {
        return QStringLiteral("无电池");
    }
    switch (power.chargeState) {
    case core::ChargeState::Charging: return QStringLiteral("充电中");
    case core::ChargeState::Discharging: return QStringLiteral("电池供电");
    case core::ChargeState::Full: return QStringLiteral("已充满");
    case core::ChargeState::NotCharging:
        return power.isOnAcPower ? QStringLiteral("交流电源") : QStringLiteral("未充电");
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

    outer->addWidget(new PageHeader(QStringLiteral("电源"), this));

    m_hero = new HardwareHero(HardwareKind::Power, this);
    outer->addWidget(m_hero);

    m_a = new MetricTile(QStringLiteral("电量"), this);
    m_b = new MetricTile(QStringLiteral("电源状态"), this);
    m_c = new MetricTile(QStringLiteral("剩余时间"), this);
    m_d = new MetricTile(QStringLiteral("健康度"), this);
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

    auto *panel = new SectionPanel(QStringLiteral("电池详情"), this);
    m_table = new KeyValueTable(this);
    panel->setContent(m_table);
    outer->addWidget(panel);
    outer->addStretch(1);
}

void PowerPage::setSnapshot(const core::SystemSnapshot &snapshot)
{
    const core::PowerInfo &power = snapshot.power;
    const QString powerSummary = power.isBatteryPresent
                                     ? QStringLiteral("电池 · %1").arg(stateText(power))
                                     : QStringLiteral("未检测到电池 · 交流供电信息按系统状态显示");
    m_hero->setSummary(QStringLiteral("电源与电池"), powerSummary);
    m_hero->setActivity(power.isBatteryPresent ? power.batteryPercent
                                               : core::Metric<double>::unavailable());

    m_table->clear();
    m_table->addRow(QStringLiteral("电池数量"), QString::number(power.batteryCount));
    m_table->addRow(QStringLiteral("供电来源"), power.isOnAcPower ? QStringLiteral("交流电源") : QStringLiteral("电池"));
    m_table->addRow(QStringLiteral("状态"), stateText(power));
    m_table->addRow(QStringLiteral("设计容量"), capacityText(power.designedCapacityMWh));
    m_table->addRow(QStringLiteral("满充容量"), capacityText(power.fullChargedCapacityMWh));
    m_table->addRow(QStringLiteral("循环次数"),
                    power.cycleCount.value.has_value() ? QString::number(*power.cycleCount.value)
                                                       : QStringLiteral("N/A"));
    m_table->addRow(QStringLiteral("当前容量"),
                    power.currentCapacityMWh.value.has_value()
                        ? QStringLiteral("%1 mWh").arg(QString::number(*power.currentCapacityMWh.value, 'f', 0))
                        : QStringLiteral("N/A"));
    m_table->addRow(QStringLiteral("电压"),
                    power.voltageV.value.has_value()
                        ? QStringLiteral("%1 V").arg(QString::number(*power.voltageV.value, 'f', 3))
                        : QStringLiteral("N/A"));
    m_table->addRow(QStringLiteral("功率（放电为正）"),
                    power.batteryPowerW.value.has_value()
                        ? QStringLiteral("%1 W").arg(QString::number(*power.batteryPowerW.value, 'f', 2))
                        : QStringLiteral("N/A"));
    m_table->addRow(QStringLiteral("原始速率（驱动符号）"),
                    power.rawRateMW.value.has_value()
                        ? QStringLiteral("%1 mW").arg(QString::number(*power.rawRateMW.value, 'f', 0))
                        : QStringLiteral("N/A"));

    if (!power.isBatteryPresent) {
        m_a->setText(QStringLiteral("N/A"));
        m_b->setText(QStringLiteral("无电池"));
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
        m_c->setText(QStringLiteral("%1 小时 %2 分").arg(seconds / 3600).arg((seconds % 3600) / 60));
    } else {
        m_c->setText(QStringLiteral("N/A"));
    }

    m_d->setValue(power.batteryHealthPercent, QStringLiteral("%"), 1, 0);
    m_chart->setSeries({});
}

} // namespace pulse::ui
