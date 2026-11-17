#pragma once

#include <optional>
#include <utility>
#include <vector>

#include <QColor>
#include <QWidget>

namespace pulse::ui {

enum class ChartMode { Spark, Axis };

struct Series {
    QColor color;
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

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void drawSeries(QPainter &painter, const QRectF &plot, const Series &series) const;

    ChartMode m_mode = ChartMode::Spark;
    std::vector<Series> m_series;
    double m_min = 0.0;
    double m_max = 100.0;
    int m_timeSpanSeconds = 0;
    QString m_unitSuffix;
};

} // namespace pulse::ui
