#pragma once

#include <QColor>
#include <QString>

namespace pulse::ui::theme {

/// 设计 token（AGENTS.md §8.2）。全项目唯一颜色来源。
struct Colors {
    QColor background;
    QColor surface;
    QColor secondarySurface;
    QColor primary;
    QColor text;
    QColor secondaryText;
    QColor border;
    QColor success;
    QColor warning;
    QColor danger;
    QColor cyan;
    QColor blue;
    QColor purple;
};

/// 间距与形状 token（docs/UI_DESIGN.md §5.3）。
struct Metrics {
    int gap = 16;
    int pagePadding = 24;
    int cardPadding = 16;
    int radiusCard = 6;
    int radiusChip = 4;
    int radiusBar = 2;
};

const Colors &colors();
const Metrics &metrics();

/// 把 QSS 中的 @background 等占位符替换成实际色值。
QString substituteTokens(const QString &qss, const Colors &c);

/// 读取 :/qss/pulse.qss 并完成 token 替换。
QString loadStyleSheet();

} // namespace pulse::ui::theme
