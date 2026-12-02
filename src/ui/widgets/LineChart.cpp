#include "ui/widgets/LineChart.h"

#include <algorithm>
#include <vector>

#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>

#include "ui/theme/Theme.h"

namespace pulse::ui {
namespace {
constexpr int kAxisWidth = 36;      ///< 轴标签最小宽度（实际按文本测量后取大值）
constexpr int kAxisLabelGap = 12;   ///< 标签与绘图区之间的留白
constexpr double kLineWidth = 1.5;
constexpr int kTickCount = 4;
} // namespace

LineChart::LineChart(QWidget *parent)
    : QWidget(parent)
{
    setMinimumHeight(120);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void LineChart::setMode(ChartMode mode)
{
    m_mode = mode;
    update();
}

void LineChart::setSeries(std::vector<Series> series)
{
    m_series = std::move(series);
    update();
}

void LineChart::setRange(double min, double max)
{
    m_min = min;
    m_max = (max > min) ? max : min + 1.0;
    update();
}

int LineChart::axisTickCount() const
{
    return m_mode == ChartMode::Axis ? kTickCount : 0;
}

std::vector<std::pair<int, int>> LineChart::segments(
    const std::vector<std::optional<double>> &points)
{
    std::vector<std::pair<int, int>> result;
    int start = -1;

    for (int i = 0; i < static_cast<int>(points.size()); ++i) {
        const bool valid = points[static_cast<size_t>(i)].has_value();
        if (valid && start < 0) {
            start = i;
        } else if (!valid && start >= 0) {
            result.emplace_back(start, i - 1);
            start = -1;
        }
    }
    if (start >= 0) {
        result.emplace_back(start, static_cast<int>(points.size()) - 1);
    }
    return result;
}

void LineChart::drawSeries(QPainter &painter, const QRectF &plot, const Series &series) const
{
    const int count = static_cast<int>(series.points.size());
    if (count < 2) {
        return;
    }

    painter.setPen(QPen(series.color, kLineWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);

    const auto spans = segments(series.points);
    for (const auto &span : spans) {
        QPainterPath path;
        bool started = false;

        for (int i = span.first; i <= span.second; ++i) {
            const double value = *series.points[static_cast<size_t>(i)];
            const double x = plot.left() + plot.width() * (static_cast<double>(i) / (count - 1));
            const double t = (value - m_min) / (m_max - m_min);
            const double clamped = t < 0.0 ? 0.0 : (t > 1.0 ? 1.0 : t);
            const double y = plot.bottom() - plot.height() * clamped;

            if (!started) {
                path.moveTo(x, y);
                started = true;
            } else {
                path.lineTo(x, y);
            }
        }
        painter.drawPath(path);
    }

    // 最新有效点
    for (int i = count - 1; i >= 0; --i) {
        if (!series.points[static_cast<size_t>(i)].has_value()) {
            continue;
        }
        const double value = *series.points[static_cast<size_t>(i)];
        const double x = plot.left() + plot.width() * (static_cast<double>(i) / (count - 1));
        const double t = (value - m_min) / (m_max - m_min);
        const double clamped = t < 0.0 ? 0.0 : (t > 1.0 ? 1.0 : t);
        const double y = plot.bottom() - plot.height() * clamped;
        painter.setPen(Qt::NoPen);
        painter.setBrush(series.color);
        painter.drawEllipse(QPointF(x, y), 3.0, 3.0);
        break;
    }
}

void LineChart::setTimeSpanSeconds(int seconds)
{
    m_timeSpanSeconds = qMax(0, seconds);
    update();
}

void LineChart::setUnitSuffix(const QString &suffix)
{
    m_unitSuffix = suffix;
    update();
}

bool LineChart::hasData() const
{
    for (const auto &series : m_series) {
        for (const auto &value : series.points) {
            if (value.has_value()) {
                return true;
            }
        }
    }
    return false;
}

void LineChart::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    const auto &c = theme::colors();

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.fillRect(rect(), Qt::transparent);

    QRectF plot = rect().adjusted(0, 4, 0, -4);

    // 轴标签宽度必须按真实文本量出来：固定宽度会把 "100 %" 左裁成 "00 %"。
    int axisWidth = kAxisWidth;
    std::vector<QString> tickTexts;
    if (m_mode == ChartMode::Axis) {
        tickTexts.resize(static_cast<std::size_t>(kTickCount));
        const QFontMetrics fm(font());
        for (int i = 0; i < kTickCount; ++i) {
            const double t = static_cast<double>(i) / (kTickCount - 1);
            const double value = m_min + (m_max - m_min) * t;
            QString text = QString::asprintf("%.0f", value);
            if (!m_unitSuffix.isEmpty() && i == kTickCount - 1) {
                text += QStringLiteral(" ") + m_unitSuffix;
            }
            tickTexts[static_cast<std::size_t>(i)] = text;
            axisWidth = std::max(axisWidth, fm.horizontalAdvance(text) + kAxisLabelGap);
        }

        plot.setLeft(plot.left() + axisWidth);
        if (m_timeSpanSeconds > 0) {
            plot.setBottom(plot.bottom() - 18);
        }
    }

    QColor grid = c.border;
    grid.setAlphaF(0.35);

    if (m_mode == ChartMode::Axis) {
        painter.setPen(QPen(grid, 1.0));
        const QFontMetrics fm(font());
        for (int i = 0; i < kTickCount; ++i) {
            const double t = static_cast<double>(i) / (kTickCount - 1);
            const double y = plot.bottom() - plot.height() * t;
            painter.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));

            painter.setPen(c.secondaryText);
            const QRectF labelRect(0, y - fm.height() / 2.0, axisWidth - 8, fm.height());
            painter.drawText(labelRect, Qt::AlignRight | Qt::AlignVCenter,
                             tickTexts[static_cast<std::size_t>(i)]);
            painter.setPen(QPen(grid, 1.0));
        }
    } else {
        painter.setPen(QPen(grid, 1.0));
        painter.drawLine(QPointF(plot.left(), plot.bottom()), QPointF(plot.right(), plot.bottom()));
    }

    for (const auto &series : m_series) {
        drawSeries(painter, plot, series);
    }

    // X 轴：真实时间跨度标签（左：-span，右：现在）
    if (m_mode == ChartMode::Axis && m_timeSpanSeconds > 0) {
        const QFontMetrics fm(font());
        const QRectF base(plot.left(), plot.bottom() + 3, plot.width(), fm.height());
        painter.setPen(c.secondaryText);
        painter.drawText(base, Qt::AlignLeft | Qt::AlignTop,
                         QStringLiteral("-%1s").arg(m_timeSpanSeconds));
        painter.drawText(base, Qt::AlignHCenter | Qt::AlignTop,
                         QStringLiteral("-%1s").arg(m_timeSpanSeconds / 2));
        painter.drawText(base, Qt::AlignRight | Qt::AlignTop, QStringLiteral("现在"));
    }

    if (!hasData()) {
        painter.setPen(c.secondaryText);
        painter.drawText(plot, Qt::AlignCenter, QStringLiteral("暂无历史数据"));
    }
}

} // namespace pulse::ui
