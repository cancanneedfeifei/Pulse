#pragma once

#include <QWidget>

#include "core/model/DataStatus.h"

class QLabel;

namespace pulse::ui {

/// 详情页副指标：标签在上，数值在下；Stale 时数值旁显示小圆点。
class MetricTile : public QWidget
{
    Q_OBJECT

public:
    explicit MetricTile(QString label, QWidget *parent = nullptr);

    /// sampledAtMs > 0 时用于 Stale 的 tooltip（上次成功采样时间）。
    void setValue(const core::Metric<double> &value, QString unit, int decimals = 0,
                  qint64 sampledAtMs = 0);
    void setText(QString text);

    /// 用于测试：当前显示的数值文本（含单位，或 N/A）。
    QString displayedValue() const;
    bool isStaleMarkerVisible() const;

private:
    QLabel *m_label = nullptr;
    QLabel *m_value = nullptr;
    QLabel *m_staleDot = nullptr;
};

} // namespace pulse::ui