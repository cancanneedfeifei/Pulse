#pragma once

#include "ui/pages/Page.h"

namespace pulse::ui {

class KeyValueTable;
class LineChart;
class MetricTile;
class HardwareHero;

class NetworkPage : public Page
{
    Q_OBJECT

public:
    explicit NetworkPage(QWidget *parent = nullptr);
    void setSnapshot(const core::SystemSnapshot &snapshot) override;

    /// 吞吐量曲线：最近 60 个采样点（约 60 s），单位 KB/s。
    void applyHistory(const core::HistorySnapshot &history) override;
    void setChartRangeSeconds(int seconds) override;

private:
    MetricTile *m_a = nullptr;
    MetricTile *m_b = nullptr;
    MetricTile *m_c = nullptr;
    MetricTile *m_d = nullptr;
    LineChart *m_chart = nullptr;
    class RangeSelector *m_range = nullptr;
    core::HistorySnapshot m_history;
    int m_rangeSeconds = 60;
    void renderChart();
    KeyValueTable *m_table = nullptr;
    HardwareHero *m_hero = nullptr;
};

} // namespace pulse::ui
