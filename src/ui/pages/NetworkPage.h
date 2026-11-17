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
    void setHistory(const std::vector<std::optional<double>> &rx,
                    const std::vector<std::optional<double>> &tx);

private:
    MetricTile *m_a = nullptr;
    MetricTile *m_b = nullptr;
    MetricTile *m_c = nullptr;
    MetricTile *m_d = nullptr;
    LineChart *m_chart = nullptr;
    KeyValueTable *m_table = nullptr;
    HardwareHero *m_hero = nullptr;
};

} // namespace pulse::ui
