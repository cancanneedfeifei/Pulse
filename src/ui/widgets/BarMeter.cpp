#include "ui/widgets/BarMeter.h"

#include <QPainter>

#include "ui/theme/Theme.h"

namespace pulse::ui {

BarMeter::BarMeter(QWidget *parent)
    : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void BarMeter::setValue(const core::Metric<double> &value)
{
    m_value = value;
    update();
}

void BarMeter::setMax(double max)
{
    m_max = max > 0.0 ? max : 100.0;
    update();
}

bool BarMeter::isNa() const
{
    return !m_value.value.has_value();
}

double BarMeter::ratio() const
{
    if (!m_value.value.has_value() || m_max <= 0.0) {
        return 0.0;
    }
    const double r = *m_value.value / m_max;
    return r < 0.0 ? 0.0 : (r > 1.0 ? 1.0 : r);
}

QSize BarMeter::sizeHint() const
{
    return QSize(120, 4);
}

void BarMeter::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    const auto &c = theme::colors();

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);

    const QRectF track(0, (height() - 4.0) / 2.0, width(), 4.0);

    QColor trackColor = c.secondarySurface;
    if (isNa()) {
        trackColor = c.border;
        trackColor.setAlphaF(0.35);
    }
    painter.setBrush(trackColor);
    painter.drawRoundedRect(track, theme::metrics().radiusBar, theme::metrics().radiusBar);

    if (!isNa() && ratio() > 0.0) {
        QRectF fill = track;
        fill.setWidth(track.width() * ratio());
        const double percent = *m_value.value;
        painter.setBrush(percent >= 95.0 ? c.danger : (percent >= 80.0 ? c.warning : c.primary));
        painter.drawRoundedRect(fill, theme::metrics().radiusBar, theme::metrics().radiusBar);
    }
}

} // namespace pulse::ui
