#include "ui/pages/MemoryPage.h"

#include <QHBoxLayout>
#include <QVBoxLayout>

#include "core/model/SystemSnapshot.h"
#include "ui/widgets/KeyValueTable.h"
#include "ui/widgets/LineChart.h"
#include "ui/widgets/MetricTile.h"
#include "ui/widgets/PageHeader.h"
#include "ui/theme/Theme.h"
#include "ui/widgets/SectionPanel.h"
#include "ui/widgets/HardwareHero.h"
#include "ui/widgets/RangeSelector.h"

namespace pulse::ui {
namespace {
QString gb(quint64 bytes)
{
    return QStringLiteral("%1 GB").arg(QString::number(static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0), 'f', 1));
}
} // namespace

MemoryPage::MemoryPage(QWidget *parent)
    : Page(parent)
{
    setObjectName(QStringLiteral("memoryPage"));

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(16);

    outer->addWidget(new PageHeader(QStringLiteral("内存"), this));

    m_hero = new HardwareHero(HardwareKind::Memory, this);
    outer->addWidget(m_hero);

    m_a = new MetricTile(QStringLiteral("使用率"), this);
    m_b = new MetricTile(QStringLiteral("已用"), this);
    m_c = new MetricTile(QStringLiteral("可用"), this);
    m_d = new MetricTile(QStringLiteral("总计"), this);
    auto *row = new QHBoxLayout();
    row->setSpacing(32);
    row->addWidget(m_a);
    row->addWidget(m_b);
    row->addWidget(m_c);
    row->addWidget(m_d);
    row->addStretch(1);
    outer->addLayout(row);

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

    auto *panel = new SectionPanel(QStringLiteral("详情"), this);
    m_table = new KeyValueTable(this);
    panel->setContent(m_table);
    outer->addWidget(panel);
    outer->addStretch(1);
}

void MemoryPage::setSnapshot(const core::SystemSnapshot &snapshot)
{
    const auto &mem = snapshot.memory;
    m_hero->setSummary(mem.totalBytes > 0 ? gb(mem.totalBytes) : QStringLiteral("内存容量 N/A"),
                       QStringLiteral("物理内存模块结构示意"));
    m_hero->setActivity(mem.usagePercent);
    m_a->setValue(mem.usagePercent, QStringLiteral("%"), 0);

    auto toGb = [](const core::Metric<quint64> &m) {
        return m.value.has_value()
                   ? core::Metric<double>::available(static_cast<double>(*m.value) / (1024.0 * 1024.0 * 1024.0))
                   : core::Metric<double>::unavailable();
    };
    m_b->setValue(toGb(mem.usedBytes), QStringLiteral("GB"), 1);
    m_c->setValue(toGb(mem.availableBytes), QStringLiteral("GB"), 1);

    if (mem.totalBytes > 0) {
        m_d->setValue(core::Metric<double>::available(static_cast<double>(mem.totalBytes) / (1024.0 * 1024.0 * 1024.0)), QStringLiteral("GB"), 1);
    } else {
        m_d->setValue(core::Metric<double>::unavailable(), QString(), 0);
    }

    m_table->clear();
    m_table->addRow(QStringLiteral("总计"), mem.totalBytes > 0 ? gb(mem.totalBytes) : QStringLiteral("N/A"));
    m_table->addRow(QStringLiteral("已提交"), mem.committedBytes.value.has_value() ? gb(*mem.committedBytes.value) : QStringLiteral("N/A"));
    m_table->addRow(QStringLiteral("缓存"), mem.cachedBytes.value.has_value() ? gb(*mem.cachedBytes.value) : QStringLiteral("N/A"));
}

void MemoryPage::setHistory(const std::vector<std::optional<double>> &usagePercent)
{
    if (usagePercent.empty()) {
        m_chart->setSeries({});
        return;
    }
    m_chart->setSeries({Series{theme::colors().primary, QStringLiteral("使用率"), usagePercent}});
}

void MemoryPage::applyHistory(const core::HistorySnapshot &history)
{
    m_history = history;
    renderChart();
}

void MemoryPage::renderChart()
{
    if (m_history.memoryUsage.isEmpty()) {
        m_chart->setUnitSuffix(QStringLiteral("%"));
        m_chart->setTimeSpanSeconds(m_rangeSeconds);
        m_chart->setSeries({});
        return;
    }

    const qint64 now = m_history.memoryUsage.timestampsMs.back();
    const auto window = m_history.memoryUsage.window(now, static_cast<qint64>(m_rangeSeconds) * 1000);

    m_chart->setTimeSpanSeconds(m_rangeSeconds);
    m_chart->setUnitSuffix(QStringLiteral("%"));
    m_chart->setRange(0.0, 100.0);
    m_chart->setSeries({Series{theme::colors().primary, QStringLiteral("使用率"), window.values}});
}


void MemoryPage::setChartRangeSeconds(int seconds)
{
    m_rangeSeconds = seconds;
    if (m_range != nullptr) {
        m_range->setRangeSeconds(seconds);
    }
    renderChart();
}
} // namespace pulse::ui
