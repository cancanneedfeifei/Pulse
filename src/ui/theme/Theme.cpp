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
