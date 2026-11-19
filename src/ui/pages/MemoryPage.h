#pragma once

#include <optional>
#include <vector>

#include "ui/pages/Page.h"

namespace pulse::ui {

class KeyValueTable;
class LineChart;
class MetricTile;
class HardwareHero;
class RangeSelector;

class MemoryPage : public Page
{
    Q_OBJECT

public:
    explicit MemoryPage(QWidget *parent = nullptr);
    void setSnapshot(const core::SystemSnapshot &snapshot) override;

    void setHistory(const std::vector<std::optional<double>> &usagePercent);
    void applyHistory(const core::HistorySnapshot &history) override;
    void setChartRangeSeconds(int seconds) override;

private:
    MetricTile *m_a = nullptr;
    MetricTile *m_b = nullptr;
    MetricTile *m_c = nullptr;
    MetricTile *m_d = nullptr;
    LineChart *m_chart = nullptr;
    KeyValueTable *m_table = nullptr;
    HardwareHero *m_hero = nullptr;
    RangeSelector *m_range = nullptr;
    core::HistorySnapshot m_history;
    int m_rangeSeconds = 60;
    void renderChart();
};

} // namespace pulse::ui
