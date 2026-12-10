#pragma once

#include <optional>
#include <utility>
#include <vector>

#include <QColor>
#include <QPointF>
#include <QString>
#include <QWidget>

namespace pulse::ui {

enum class ChartMode { Spark, Axis };

struct Series {
    QColor color;
    QString name;   ///< 悬停读数里的名字（空则显示"值"）
    std::vector<std::optional<double>> points;
};

/// 历史曲线：Spark（无轴，Overview）与 Axis（带 Y 轴，详情页）。
/// 空值必须断线，不得插值。
class LineChart : public QWidget
{
    Q_OBJECT

public:
    explicit LineChart(QWidget *parent = nullptr);

    void setMode(ChartMode mode);
    ChartMode mode() const { return m_mode; }

    void setSeries(std::vector<Series> series);
    void setRange(double min, double max);

    /// X 轴显示真实时间跨度（秒）；0 表示不显示时间标签。
    void setTimeSpanSeconds(int seconds);
    int timeSpanSeconds() const { return m_timeSpanSeconds; }

    /// 只读访问当前序列（测试与诊断用）。
    const std::vector<Series> &series() const { return m_series; }

    /// Y 轴单位后缀（如 °C / KB/s），为空则不显示。
    void setUnitSuffix(const QString &suffix);

    /// 是否没有任何可绘制数据点（用于绘制空态提示）。
    bool hasData() const;

    /// Y 轴刻度数量（Spark 模式为 0）。
    int axisTickCount() const;

    /// 连续有效点的下标区间；空值处断开。纯函数，便于测试。
    static std::vector<std::pair<int, int>> segments(
        const std::vector<std::optional<double>> &points);

    /// 光标 x（相对控件）落在哪个数据点；无数据时返回 -1。纯函数，便于测试。
    static int indexAtX(double x, double plotLeft, double plotWidth, int count);

    /// 悬停时数值的文字形式（小数位按量级选），供读数框使用。
    static QString formatHoverValue(double value);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    void drawSeries(QPainter &painter, const QRectF &plot, const Series &series) const;
    void drawHoverReadout(QPainter &painter, const QRectF &plot) const;

    /// 绘图区（扣除 Y 轴标签与 X 轴时间标签）。paintEvent 与鼠标事件共用，保证坐标一致。
    QRectF plotRect(int &axisWidth) const;

    ChartMode m_mode = ChartMode::Spark;
    std::vector<Series> m_series;
    double m_min = 0.0;
    double m_max = 100.0;
    int m_timeSpanSeconds = 0;
    QString m_unitSuffix;

    bool m_hoverActive = false;
    int m_hoverIndex = -1;
    QPointF m_hoverPos;
};

} // namespace pulse::ui
