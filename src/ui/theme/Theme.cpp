#include "ui/theme/Theme.h"

#include <QFile>
#include <QStringList>

namespace pulse::ui::theme {
namespace {

const Colors kColors{
    QColor(0x0B, 0x0F, 0x14), // background
    QColor(0x15, 0x1C, 0x25), // surface
    QColor(0x1C, 0x26, 0x32), // secondarySurface
    QColor(0xA3, 0xFF, 0x5F), // primary
    QColor(0xE8, 0xED, 0xF2), // text
    QColor(0x8B, 0x98, 0xA8), // secondaryText
    QColor(0x28, 0x32, 0x3E), // border
    QColor(0xA3, 0xFF, 0x5F), // success
    QColor(0xFF, 0xB4, 0x54), // warning
    QColor(0xFF, 0x65, 0x73), // danger
    QColor(0x5F, 0xD9, 0xE8), // cyan
    QColor(0x78, 0xA5, 0xFF), // blue
    QColor(0xB0, 0x8C, 0xFF), // purple
};

const Metrics kMetrics{};

} // namespace

const Colors &colors()
{
    return kColors;
}

const Metrics &metrics()
{
    return kMetrics;
}

QString substituteTokens(const QString &qss, const Colors &c)
{
    QString out = qss;
    out.replace(QStringLiteral("@background"), c.background.name());
    out.replace(QStringLiteral("@surface"), c.surface.name());
    out.replace(QStringLiteral("@secondarySurface"), c.secondarySurface.name());
    out.replace(QStringLiteral("@primary"), c.primary.name());
    out.replace(QStringLiteral("@text"), c.text.name());
    out.replace(QStringLiteral("@secondaryText"), c.secondaryText.name());
    out.replace(QStringLiteral("@border"), c.border.name());
    out.replace(QStringLiteral("@success"), c.success.name());
    out.replace(QStringLiteral("@warning"), c.warning.name());
    out.replace(QStringLiteral("@danger"), c.danger.name());
    out.replace(QStringLiteral("@cyan"), c.cyan.name());
    out.replace(QStringLiteral("@blue"), c.blue.name());
    out.replace(QStringLiteral("@purple"), c.purple.name());
    return out;
}

QString loadStyleSheet()
{
    QFile file(QStringLiteral(":/qss/pulse.qss"));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {};
    }
    return substituteTokens(QString::fromUtf8(file.readAll()), kColors);
}

} // namespace pulse::ui::theme
