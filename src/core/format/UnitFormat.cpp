#include "core/format/UnitFormat.h"

#include <array>

#include <QStringList>

namespace pulse::core {
namespace {

QString scaled(double value, const std::array<const char *, 5> &units, double *result)
{
    int unit = 0;
    while (value >= 1024.0 && unit < 4) {
        value /= 1024.0;
        ++unit;
    }
    *result = value;
    return QString::fromLatin1(units[static_cast<size_t>(unit)]);
}

} // namespace

UnitValue splitBytes(quint64 bytes)
{
    static const std::array<const char *, 5> kUnits{"B", "KB", "MB", "GB", "TB"};
    UnitValue result;
    result.unit = scaled(static_cast<double>(bytes), kUnits, &result.value);
    result.decimals = (result.unit == QStringLiteral("B")) ? 0 : 1;
    return result;
}

UnitValue splitRate(double bytesPerSecond)
{
    static const std::array<const char *, 5> kUnits{"B/s", "KB/s", "MB/s", "GB/s", "TB/s"};
    UnitValue result;
    result.unit = scaled(bytesPerSecond, kUnits, &result.value);
    result.decimals = (result.unit == QStringLiteral("B/s")) ? 0 : 1;
    return result;
}

UnitValue splitMegabytesPerSecond(double bytesPerSecond)
{
    constexpr double kMegabyte = 1024.0 * 1024.0;
    UnitValue result;
    result.value = bytesPerSecond / kMegabyte;
    result.unit = QStringLiteral("MB/s");
    result.decimals = 2;
    return result;
}

QString formatBytes(quint64 bytes, int decimals)
{
    static const std::array<const char *, 5> kUnits{"B", "KB", "MB", "GB", "TB"};
    double value = 0.0;
    const QString unit = scaled(static_cast<double>(bytes), kUnits, &value);
    const int digits = (unit == QStringLiteral("B")) ? 0 : decimals;
    return QStringLiteral("%1 %2").arg(QString::number(value, 'f', digits), unit);
}

QString formatRate(double bytesPerSecond, int decimals)
{
    static const std::array<const char *, 5> kUnits{"B/s", "KB/s", "MB/s", "GB/s", "TB/s"};
    double value = 0.0;
    const QString unit = scaled(bytesPerSecond, kUnits, &value);
    const int digits = (unit == QStringLiteral("B/s")) ? 0 : decimals;
    return QStringLiteral("%1 %2").arg(QString::number(value, 'f', digits), unit);
}

QString formatMhz(double mhz)
{
    if (mhz >= 1000.0) {
        return QStringLiteral("%1 GHz").arg(QString::number(mhz / 1000.0, 'f', 2));
    }
    return QStringLiteral("%1 MHz").arg(QString::number(mhz, 'f', 0));
}

QString formatPercent(double percent, int decimals)
{
    return QStringLiteral("%1%").arg(QString::number(percent, 'f', decimals));
}

} // namespace pulse::core