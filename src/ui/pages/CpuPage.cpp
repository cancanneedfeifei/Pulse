#include "ui/pages/CpuPage.h"

#include <cmath>

#include <QGridLayout>
#include <QLabel>
#include <QtMath>
#include <QVBoxLayout>

#include "core/model/SystemSnapshot.h"
#include "ui/widgets/BarMeter.h"
#include "ui/widgets/LineChart.h"
#include "ui/widgets/MetricTile.h"
#include "ui/widgets/PageHeader.h"
#include "ui/theme/Theme.h"
#include "ui/widgets/SectionPanel.h"
#include "ui/widgets/HardwareHero.h"
#include "ui/widgets/RangeSelector.h"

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

    m_range = new RangeSelector(this);
    connect(m_range, &RangeSelector::rangeChanged, this, [this](int seconds) {
        m_rangeSeconds = seconds;
        renderChart();
    });
    outer->addWidget(m_range);

    m_chart = new LineChart(this);
    m_chart->setMode(ChartMode::Axis);
    m_chart->setRange(0.0, 100.0);
    m_chart->setMinimumHeight(180);
    outer->addWidget(m_chart);

    auto *panel = new SectionPanel(QStringLiteral("各核心（逻辑处理器）"), this);
    m_coreHost = new QWidget(this);
    m_coreGrid = new QGridLayout(m_coreHost);
    m_coreGrid->setContentsMargins(0, 0, 0, 0);
    m_coreGrid->setSpacing(10);
    panel->setContent(m_coreHost);
    outer->addWidget(panel);
    outer->addStretch(1);
}

void CpuPage::rebuildCoreCells(int count)
{
    if (count == m_coreCount) {
        return;
    }

    // 清空旧格子
    while (QLayoutItem *item = m_coreGrid->takeAt(0)) {
        if (QWidget *widget = item->widget()) {
            widget->deleteLater();
        }
        delete item;
    }
    m_coreMeters.clear();
    m_coreValues.clear();
    m_coreCount = count;

    for (int i = 0; i < count; ++i) {
        auto *cell = new QWidget(m_coreHost);

        auto *column = new QVBoxLayout(cell);
        column->setContentsMargins(0, 0, 0, 0);
        column->setSpacing(4);

        auto *headerRow = new QHBoxLayout();
        headerRow->setContentsMargins(0, 0, 0, 0);
        headerRow->setSpacing(4);

        auto *name = new QLabel(QStringLiteral("C%1").arg(i), cell);
        name->setObjectName(QStringLiteral("coreName"));
        name->setToolTip(QStringLiteral("逻辑处理器 %1（C%2）").arg(i).arg(i));

        auto *value = new QLabel(QStringLiteral("N/A"), cell);
        value->setObjectName(QStringLiteral("coreValue"));

        headerRow->addWidget(name);
        headerRow->addStretch(1);
        headerRow->addWidget(value);

        auto *meter = new BarMeter(cell);
        meter->setObjectName(QStringLiteral("coreMeter"));

        column->addLayout(headerRow);
        column->addWidget(meter);

        m_coreGrid->addWidget(cell, i / 4, i % 4);
        m_coreMeters.push_back(meter);
        m_coreValues.push_back(value);
    }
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

    rebuildCoreCells(static_cast<int>(cpu.perCoreUsagePercent.size()));

    for (size_t i = 0; i < m_coreMeters.size(); ++i) {
        const auto &metric = i < cpu.perCoreUsagePercent.size()
                                 ? cpu.perCoreUsagePercent.at(i)
                                 : core::Metric<double>::unavailable();
        m_coreMeters[i]->setValue(metric);

        if (metric.value.has_value()) {
            m_coreValues[i]->setText(QStringLiteral("%1%").arg(qRound(*metric.value)));
        } else {
            m_coreValues[i]->setText(QStringLiteral("N/A"));
        }
    }
}

void CpuPage::setHistory(const std::vector<std::optional<double>> &usagePercent)
{
    if (usagePercent.empty()) {
        m_chart->setSeries({});
        return;
    }
    m_chart->setSeries({Series{theme::colors().primary, QStringLiteral("使用率"), usagePercent}});
}

void CpuPage::applyHistory(const core::HistorySnapshot &history)
{
    m_history = history;
    renderChart();
}

void CpuPage::renderChart()
{
    if (m_history.cpuUsage.isEmpty()) {
        m_chart->setUnitSuffix(QStringLiteral("%"));
        m_chart->setTimeSpanSeconds(m_rangeSeconds);
        m_chart->setSeries({});
        return;
    }

    const qint64 now = m_history.cpuUsage.timestampsMs.back();
    const auto window = m_history.cpuUsage.window(now, static_cast<qint64>(m_rangeSeconds) * 1000);

    m_chart->setTimeSpanSeconds(m_rangeSeconds);
    m_chart->setUnitSuffix(QStringLiteral("%"));
    m_chart->setRange(0.0, 100.0);
    m_chart->setSeries({Series{theme::colors().primary, QStringLiteral("使用率"), window.values}});
}


void CpuPage::setChartRangeSeconds(int seconds)
{
    m_rangeSeconds = seconds;
    if (m_range != nullptr) {
        m_range->setRangeSeconds(seconds);
    }
    renderChart();
}
} // namespace pulse::ui

