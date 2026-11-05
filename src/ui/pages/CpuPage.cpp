#include "ui/pages/CpuPage.h"

#include <cmath>

#include <QGridLayout>
#include <QVBoxLayout>

#include "core/model/SystemSnapshot.h"
#include "ui/widgets/BarMeter.h"
#include "ui/widgets/LineChart.h"
#include "ui/widgets/MetricTile.h"
#include "ui/widgets/PageHeader.h"
#include "ui/theme/Theme.h"
#include "ui/widgets/SectionPanel.h"

namespace pulse::ui {
namespace {

QHBoxLayout *makeTileRow(std::initializer_list<MetricTile *> tiles, QWidget *parent)
{
    auto *row = new QHBoxLayout();
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(32);
    for (auto *tile : tiles) {
        row->addWidget(tile);
        Q_UNUSED(parent);
    }
    row->addStretch(1);
    return row;
}

std::vector<Series> demoSeries(double base, double amplitude)
{
    std::vector<std::optional<double>> points;
    points.reserve(60);
    for (int i = 0; i < 60; ++i) {
        const double t = static_cast<double>(i) / 59.0;
        points.emplace_back(base + amplitude * (std::sin(t * 6.2831 * 3.0) * 0.5 + 0.5));
    }
    return {Series{theme::colors().primary, points}};
}

} // namespace

CpuPage::CpuPage(QWidget *parent)
    : Page(parent)
{
    setObjectName(QStringLiteral("cpuPage"));

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(16);

    auto *header = new PageHeader(QStringLiteral("CPU"), this);
    outer->addWidget(header);

    m_usage = new MetricTile(QStringLiteral("USAGE"), this);
    m_temp = new MetricTile(QStringLiteral("TEMPERATURE"), this);
    m_clock = new MetricTile(QStringLiteral("CLOCK"), this);
    m_power = new MetricTile(QStringLiteral("PACKAGE POWER"), this);
    outer->addLayout(makeTileRow({m_usage, m_temp, m_clock, m_power}, this));

    m_chart = new LineChart(this);
    m_chart->setMode(ChartMode::Axis);
    m_chart->setRange(0.0, 100.0);
    m_chart->setMinimumHeight(180);
    outer->addWidget(m_chart);

    auto *panel = new SectionPanel(QStringLiteral("PER CORE"), this);
    m_coreHost = new QWidget(this);
    auto *coreGrid = new QGridLayout(m_coreHost);
    coreGrid->setContentsMargins(0, 0, 0, 0);
    coreGrid->setSpacing(8);
    for (int i = 0; i < 12; ++i) {
        auto *meter = new BarMeter(m_coreHost);
        meter->setObjectName(QStringLiteral("coreMeter"));
        coreGrid->addWidget(meter, i / 4, i % 4);
    }
    panel->setContent(m_coreHost);
    outer->addWidget(panel);
    outer->addStretch(1);
}

void CpuPage::setSnapshot(const core::SystemSnapshot &snapshot)
{
    const auto &cpu = snapshot.cpu;
    m_usage->setValue(cpu.usagePercent, QStringLiteral("%"), 0);
    m_temp->setValue(cpu.temperatureC, QStringLiteral("°C"), 0);
    m_clock->setValue(cpu.currentClockMHz, QStringLiteral("MHz"), 0);
    m_power->setValue(cpu.packagePowerW, QStringLiteral("W"), 1);

    m_chart->setSeries(cpu.usagePercent.value.has_value()
                           ? demoSeries(*cpu.usagePercent.value, 25.0)
                           : std::vector<Series>{});

    const auto meters = m_coreHost->findChildren<BarMeter *>(QStringLiteral("coreMeter"));
    for (auto *meter : meters) {
        meter->setValue(core::Metric<double>::unavailable());
    }
    for (int i = 0; i < static_cast<int>(cpu.perCoreUsagePercent.size())
                    && i < meters.size(); ++i) {
        meters.at(i)->setValue(cpu.perCoreUsagePercent.at(static_cast<size_t>(i)));
    }
}

} // namespace pulse::ui

