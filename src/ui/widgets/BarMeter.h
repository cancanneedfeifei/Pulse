#pragma once

#include <QWidget>

#include "core/model/DataStatus.h"

namespace pulse::ui {

/// 进度条：轨道 + 填充，高 4px。N/A 时绘制为低对比轨道。
class BarMeter : public QWidget
{
    Q_OBJECT

public:
    explicit BarMeter(QWidget *parent = nullptr);

    void setValue(const core::Metric<double> &value);
    void setMax(double max);

    /// 0..1 的填充比例（N/A 时为 0）。
    double ratio() const;
    bool isNa() const;

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    core::Metric<double> m_value;
    double m_max = 100.0;
};

} // namespace pulse::ui
