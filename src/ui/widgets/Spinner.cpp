#include "ui/widgets/Spinner.h"

#include <QHideEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QShowEvent>
#include <QTimer>

#include "ui/theme/Theme.h"

namespace pulse::ui {
namespace {

constexpr int kSize = 16;
constexpr int kStepDegrees = 30;
constexpr int kIntervalMs = 50;
constexpr int kArcDegrees = 270;

} // namespace

Spinner::Spinner(QWidget *parent)
    : QWidget(parent)
{
    setFixedSize(kSize, kSize);
    setAttribute(Qt::WA_TransparentForMouseEvents, true);

    // 计时器必须先建好：setVisible(false) 会立刻走一次 hideEvent -> stop()。
    m_timer = new QTimer(this);
    m_timer->setInterval(kIntervalMs);
    connect(m_timer, &QTimer::timeout, this, [this] {
        m_angle = (m_angle + kStepDegrees) % 360;
        update();
    });

    setVisible(false);
}

void Spinner::start()
{
    if (m_timer == nullptr) {
        return;
    }
    m_angle = 0;
    update();
    if (!m_timer->isActive()) {
        m_timer->start();
    }
}

void Spinner::stop()
{
    if (m_timer == nullptr) {
        return;
    }
    if (m_timer->isActive()) {
        m_timer->stop();
    }
    m_angle = 0;
    update();
}

bool Spinner::isSpinning() const
{
    return m_timer != nullptr && m_timer->isActive();
}

QSize Spinner::sizeHint() const
{
    return QSize(kSize, kSize);
}

QSize Spinner::minimumSizeHint() const
{
    return QSize(kSize, kSize);
}

void Spinner::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    if (!isSpinning()) {
        return;
    }

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const qreal side = qMin(width(), height());
    const QRectF box((width() - side) / 2.0 + 1.6, (height() - side) / 2.0 + 1.6, side - 3.2, side - 3.2);

    QPen pen(theme::colors().primary);
    pen.setWidthF(2.0);
    pen.setCapStyle(Qt::RoundCap);
    painter.setPen(pen);
    // Qt 的角度单位是 1/16 度，正方向为逆时针；负的起始角让弧线顺时针旋转。
    painter.drawArc(box, -m_angle * 16, kArcDegrees * 16);
}

void Spinner::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    start();
}

void Spinner::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    stop();
}

} // namespace pulse::ui
