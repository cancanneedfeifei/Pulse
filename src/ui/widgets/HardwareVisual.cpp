#include "ui/widgets/HardwareVisual.h"

#include <algorithm>
#include <cmath>

#include <QPainter>
#include <QPainterPath>

#include "ui/theme/Theme.h"

namespace pulse::ui {
namespace {

QColor alpha(QColor color, int value)
{
    color.setAlpha(value);
    return color;
}

void rounded(QPainter &p, const QRectF &rect, qreal radius, QColor fill,
             QColor stroke = Qt::transparent, qreal width = 0.0)
{
    p.setBrush(fill);
    p.setPen(width > 0.0 ? QPen(stroke, width) : Qt::NoPen);
    p.drawRoundedRect(rect, radius, radius);
}

void drawChip(QPainter &p, const QRectF &r, QColor accent)
{
    const qreal pin = r.width() * 0.055;
    p.setPen(QPen(alpha(accent, 135), pin * 0.42, Qt::SolidLine, Qt::RoundCap));
    for (int i = 1; i <= 4; ++i) {
        const qreal t = static_cast<qreal>(i) / 5.0;
        p.drawLine(QPointF(r.left() + r.width() * t, r.top() - pin),
                   QPointF(r.left() + r.width() * t, r.top() + pin * 0.25));
        p.drawLine(QPointF(r.left() + r.width() * t, r.bottom() - pin * 0.25),
                   QPointF(r.left() + r.width() * t, r.bottom() + pin));
        p.drawLine(QPointF(r.left() - pin, r.top() + r.height() * t),
                   QPointF(r.left() + pin * 0.25, r.top() + r.height() * t));
        p.drawLine(QPointF(r.right() - pin * 0.25, r.top() + r.height() * t),
                   QPointF(r.right() + pin, r.top() + r.height() * t));
    }
    rounded(p, r.adjusted(-pin * 0.25, -pin * 0.25, pin * 0.25, pin * 0.25),
            r.width() * 0.08, QColor(31, 43, 54), alpha(accent, 180), 1.2);
    rounded(p, r.adjusted(r.width() * 0.11, r.height() * 0.11,
                          -r.width() * 0.11, -r.height() * 0.11),
            r.width() * 0.05, QColor(66, 79, 89), alpha(QColor(220, 231, 238), 95), 1.0);
    rounded(p, r.adjusted(r.width() * 0.25, r.height() * 0.25,
                          -r.width() * 0.25, -r.height() * 0.25),
            r.width() * 0.035, QColor(17, 25, 33), alpha(accent, 220), 1.0);
}

void drawFan(QPainter &p, QPointF center, qreal radius, QColor accent)
{
    p.setPen(QPen(alpha(accent, 130), 1.1));
    p.setBrush(QColor(20, 29, 39));
    p.drawEllipse(center, radius, radius);
    p.setPen(Qt::NoPen);
    p.setBrush(alpha(accent, 35));
    p.drawEllipse(center, radius * 0.81, radius * 0.81);
    for (int blade = 0; blade < 7; ++blade) {
        p.save();
        p.translate(center);
        p.rotate(blade * 360.0 / 7.0);
        QPainterPath path;
        path.moveTo(radius * 0.13, -radius * 0.08);
        path.cubicTo(radius * 0.35, -radius * 0.56, radius * 0.70, -radius * 0.48,
                     radius * 0.66, -radius * 0.24);
        path.cubicTo(radius * 0.52, -radius * 0.02, radius * 0.28, radius * 0.06,
                     radius * 0.13, -radius * 0.08);
        p.setBrush(alpha(accent, 80));
        p.drawPath(path);
        p.restore();
    }
    p.setBrush(QColor(55, 68, 78));
    p.drawEllipse(center, radius * 0.17, radius * 0.17);
    p.setBrush(accent);
    p.drawEllipse(center, radius * 0.055, radius * 0.055);
}

} // namespace

HardwareVisual::HardwareVisual(HardwareKind kind, QWidget *parent)
    : QWidget(parent)
    , m_kind(kind)
{
    setMinimumSize(110, 82);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
}

void HardwareVisual::setActivity(const core::Metric<double> &percent)
{
    m_activity = percent;
    update();
}

void HardwareVisual::setStorageKind(StorageVisualKind kind)
{
    m_storageKind = kind;
    update();
}

QSize HardwareVisual::sizeHint() const
{
    return QSize(230, 150);
}

void HardwareVisual::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    const auto &c = theme::colors();
    const qreal scale = qMin(width() / 240.0, height() / 160.0);
    if (scale <= 0.0) {
        return;
    }
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.translate((width() - 240.0 * scale) / 2.0, (height() - 160.0 * scale) / 2.0);
    p.scale(scale, scale);

    QColor accent = c.primary;
    if (m_activity.value.has_value() && *m_activity.value >= 97.0) {
        accent = c.danger;
    } else if (m_activity.value.has_value() && *m_activity.value >= 85.0) {
        accent = c.warning;
    }
    const qreal activity = m_activity.value.has_value()
                               ? std::clamp(*m_activity.value / 100.0, 0.0, 1.0)
                               : 0.0;
    const QColor outline = alpha(accent, 110 + static_cast<int>(activity * 95.0));

    switch (m_kind) {
    case HardwareKind::Processor: {
        const QRectF body(60, 23, 120, 112);
        p.setPen(Qt::NoPen);
        p.setBrush(alpha(accent, 18 + static_cast<int>(activity * 24.0)));
        p.drawEllipse(body.adjusted(-10, -8, 10, 9));
        drawChip(p, body, accent);
        p.setPen(QPen(alpha(QColor(230, 238, 242), 100), 1));
        p.drawLine(86, 42, 154, 42);
        p.drawLine(86, 114, 154, 114);
        p.setPen(QPen(outline, 1.4));
        p.drawRoundedRect(QRectF(92, 55, 56, 56), 8, 8);
        break;
    }
    case HardwareKind::GraphicsCard: {
        const QRectF board(23, 47, 194, 68);
        rounded(p, board.adjusted(3, 7, -4, 11), 9, QColor(7, 12, 18), alpha(c.border, 180));
        rounded(p, board, 8, QColor(27, 39, 51), outline, 1.3);
        rounded(p, QRectF(18, 65, 13, 29), 3, QColor(173, 144, 91), alpha(QColor(235, 200, 136), 190));
        rounded(p, QRectF(189, 58, 20, 43), 4, QColor(17, 26, 36), alpha(c.border, 200));
        drawFan(p, QPointF(79, 81), 26, accent);
        drawFan(p, QPointF(154, 81), 26, c.cyan);
        p.setPen(QPen(alpha(QColor(215, 226, 234), 115), 2));
        p.drawLine(48, 119, 182, 119);
        break;
    }
    case HardwareKind::Memory: {
        const QRectF stick(24, 58, 192, 43);
        rounded(p, stick.adjusted(0, 4, 0, 9), 5, QColor(14, 30, 32), outline, 1.2);
        rounded(p, QRectF(35, 62, 170, 26), 3, QColor(30, 54, 53), alpha(c.cyan, 110));
        for (int i = 0; i < 8; ++i) {
            const QRectF chip(42 + i * 21, 66, 14, 18);
            rounded(p, chip, 2, QColor(10, 18, 24), alpha(QColor(130, 153, 159), 110), 0.8);
            p.setPen(QPen(alpha(accent, 130), 0.8));
            p.drawLine(chip.left() + 3, chip.top() + 4, chip.right() - 3, chip.top() + 4);
        }
        p.setPen(QPen(QColor(190, 166, 106), 2));
        for (int i = 0; i < 13; ++i) {
            const qreal x = 37 + i * 13.5;
            if (x > 112 && x < 128) continue;
            p.drawLine(QPointF(x, 101), QPointF(x, 113));
        }
        break;
    }
    case HardwareKind::Storage: {
        if (m_storageKind == StorageVisualKind::Ssd) {
            QPainterPath pcb;
            pcb.moveTo(36, 53); pcb.lineTo(195, 53); pcb.lineTo(210, 68);
            pcb.lineTo(210, 99); pcb.lineTo(36, 99); pcb.closeSubpath();
            p.setPen(QPen(outline, 1.3)); p.setBrush(QColor(22, 48, 43)); p.drawPath(pcb);
            rounded(p, QRectF(50, 60, 41, 31), 3, QColor(15, 23, 29), alpha(c.border, 180), 1);
            rounded(p, QRectF(98, 60, 43, 31), 3, QColor(15, 23, 29), alpha(c.border, 180), 1);
            rounded(p, QRectF(148, 60, 43, 31), 3, QColor(15, 23, 29), alpha(c.border, 180), 1);
            p.setPen(QPen(alpha(c.cyan, 145), 1));
            p.drawLine(58, 67, 83, 67); p.drawLine(106, 67, 133, 67); p.drawLine(156, 67, 183, 67);
            p.setPen(QPen(QColor(191, 159, 94), 2));
            for (int i = 0; i < 7; ++i) p.drawLine(178 + i * 4, 100, 178 + i * 4, 111);
            p.setPen(QPen(alpha(QColor(220, 228, 230), 100), 1)); p.setBrush(Qt::NoBrush);
            p.drawEllipse(QPointF(199, 76), 3, 3);
        } else {
            rounded(p, QRectF(43, 40, 154, 82), 12,
                    m_storageKind == StorageVisualKind::Hdd ? QColor(40, 50, 59) : QColor(29, 42, 54),
                    outline, 1.4);
            p.setPen(QPen(alpha(QColor(205, 218, 227), 130), 1.1));
            p.setBrush(QColor(22, 31, 39));
            p.drawEllipse(QRectF(63, 50, 75, 62));
            p.setBrush(QColor(41, 53, 62));
            p.drawEllipse(QRectF(71, 57, 59, 48));
            p.setBrush(QColor(11, 19, 26));
            p.drawEllipse(QPointF(100, 81), 8, 8);
            if (m_storageKind == StorageVisualKind::Hdd) {
                p.setPen(QPen(alpha(QColor(215, 223, 228), 165), 3.0, Qt::SolidLine, Qt::RoundCap));
                p.drawLine(QPointF(172, 56), QPointF(127, 91));
                p.setBrush(accent); p.setPen(Qt::NoPen); p.drawEllipse(QPointF(172, 56), 5, 5);
            } else {
                for (int i = 0; i < 3; ++i) {
                    rounded(p, QRectF(148, 55 + i * 18, 34, 11), 2, QColor(13, 22, 29), alpha(c.border, 190));
                }
            }
            p.setPen(QPen(alpha(QColor(220, 228, 230), 100), 1)); p.setBrush(Qt::NoBrush);
            p.drawEllipse(QPointF(184, 107), 2.5, 2.5);
        }
        break;
    }
    case HardwareKind::Network: {
        rounded(p, QRectF(42, 63, 156, 52), 8, QColor(23, 38, 51), outline, 1.3);
        rounded(p, QRectF(56, 76, 44, 25), 3, QColor(9, 17, 24), alpha(c.cyan, 170), 1);
        for (int i = 0; i < 4; ++i) {
            rounded(p, QRectF(61 + i * 9, 82, 5, 13), 1, i < 3 ? accent : c.secondaryText);
        }
        p.setPen(QPen(alpha(c.cyan, 120), 2));
        for (int i = 0; i < 3; ++i) {
            const qreal r = 17 + i * 13;
            QRectF arc(120 - r, 47 - r, 2 * r, 2 * r);
            p.drawArc(arc, 35 * 16, 110 * 16);
            p.drawArc(arc, 35 * 16, -110 * 16);
        }
        p.setPen(Qt::NoPen); p.setBrush(accent); p.drawEllipse(QPointF(120, 47), 3, 3);
        p.setPen(QPen(alpha(QColor(205, 219, 228), 130), 2));
        p.drawLine(77, 122, 165, 122);
        break;
    }
    case HardwareKind::Power: {
        rounded(p, QRectF(46, 52, 149, 63), 10, QColor(26, 39, 50), outline, 1.4);
        rounded(p, QRectF(195, 72, 11, 22), 3, QColor(105, 123, 137));
        const QRectF interior(54, 60, 133, 47);
        rounded(p, interior, 5, QColor(11, 18, 25), alpha(c.border, 190));
        if (m_activity.value.has_value()) {
            const QRectF fill(interior.left() + 4, interior.top() + 4,
                              (interior.width() - 8) * activity, interior.height() - 8);
            rounded(p, fill, 3, accent);
        }
        QPainterPath bolt;
        bolt.moveTo(124, 64); bolt.lineTo(109, 85); bolt.lineTo(120, 85);
        bolt.lineTo(113, 102); bolt.lineTo(134, 78); bolt.lineTo(122, 78); bolt.closeSubpath();
        p.setPen(Qt::NoPen); p.setBrush(QColor(225, 235, 239)); p.drawPath(bolt);
        break;
    }
    }
}

} // namespace pulse::ui
