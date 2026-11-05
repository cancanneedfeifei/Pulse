#pragma once

#include "ui/pages/Page.h"

class QLabel;

namespace pulse::ui {

class BarMeter;
class LineChart;
class MetricTile;

class CpuPage : public Page
{
    Q_OBJECT

public:
    explicit CpuPage(QWidget *parent = nullptr);
    void setSnapshot(const core::SystemSnapshot &snapshot) override;

private:
    MetricTile *m_usage = nullptr;
    MetricTile *m_temp = nullptr;
    MetricTile *m_clock = nullptr;
    MetricTile *m_power = nullptr;
    LineChart *m_chart = nullptr;
    QWidget *m_coreHost = nullptr;
};

} // namespace pulse::ui
