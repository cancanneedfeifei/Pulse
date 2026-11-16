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
#include "ui/widgets/HardwareHero.h"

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

    m_hero = new HardwareHero(HardwareKind::Processor, this);
    outer->addWidget(m_hero);

    m_usage = new MetricTile(QStringLiteral("使用率"), this);
    // 语义：ACPI 热区温度，不是 CPU 核心/封装温度
    m_temp = new MetricTile(QStringLiteral("ACPI 热区"), this);
    m_clock = new MetricTile(QStringLiteral("频率"), this);
    m_power = new MetricTile(QStringLiteral("封装功耗"), this);
    outer->addLayout(makeTileRow({m_usage, m_temp, m_clock, m_power}, this));

    m_chart = new LineChart(this);
    m_chart->setMode(ChartMode::Axis);
    m_chart->setRange(0.0, 100.0);
    m_chart->setMinimumHeight(180);
    outer->addWidget(m_chart);

    auto *panel = new SectionPanel(QStringLiteral("各核心"), this);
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
    QString coreInfo = QStringLiteral("核心 / 线程信息不可用");
    if (cpu.physicalCores > 0 && cpu.logicalCores > 0) {
        coreInfo = QStringLiteral("%1 核 · %2 线程").arg(cpu.physicalCores).arg(cpu.logicalCores);
    }
    m_hero->setSummary(cpu.modelName.isEmpty() ? QStringLiteral("CPU 型号 N/A") : cpu.modelName,
                       coreInfo);
    m_hero->setActivity(cpu.usagePercent);
    m_usage->setValue(cpu.usagePercent, QStringLiteral("%"), 0);
    m_temp->setValue(cpu.temperatureC, QStringLiteral("°C"), 0);
    m_clock->setValue(cpu.currentClockMHz, QStringLiteral("MHz"), 0);
    m_power->setValue(cpu.packagePowerW, QStringLiteral("W"), 1);

    // 曲线由 setHistory() 驱动，这里不造数据

    const auto meters = m_coreHost->findChildren<BarMeter *>(QStringLiteral("coreMeter"));
    for (auto *meter : meters) {
        meter->setValue(core::Metric<double>::unavailable());
    }
    for (int i = 0; i < static_cast<int>(cpu.perCoreUsagePercent.size())
                    && i < meters.size(); ++i) {
        meters.at(i)->setValue(cpu.perCoreUsagePercent.at(static_cast<size_t>(i)));
    }
}

void CpuPage::setHistory(const std::vector<std::optional<double>> &usagePercent)
{
    if (usagePercent.empty()) {
        m_chart->setSeries({});
        return;
    }
    m_chart->setSeries({Series{theme::colors().primary, usagePercent}});
}

} // namespace pulse::ui

