#pragma once

#include <optional>
#include <vector>

#include "ui/pages/Page.h"

class QLabel;

namespace pulse::ui {

class BarMeter;
class LineChart;
class MetricTile;
class HardwareHero;

class CpuPage : public Page
{
    Q_OBJECT

public:
    explicit CpuPage(QWidget *parent = nullptr);
    void setSnapshot(const core::SystemSnapshot &snapshot) override;

    /// 由 SnapshotStore 的历史序列驱动曲线（空值即断线）。
    void setHistory(const std::vector<std::optional<double>> &usagePercent);

private:
    MetricTile *m_usage = nullptr;
    MetricTile *m_temp = nullptr;
    MetricTile *m_clock = nullptr;
    MetricTile *m_power = nullptr;
    LineChart *m_chart = nullptr;
    QWidget *m_coreHost = nullptr;
    HardwareHero *m_hero = nullptr;
};

} // namespace pulse::ui
