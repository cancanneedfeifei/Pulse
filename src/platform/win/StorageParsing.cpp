#include "platform/win/StorageParsing.h"

#include <QRegularExpression>
#include <QStringList>

namespace pulse::platform {
namespace {

constexpr int kNvmeLogLength = 512;
constexpr quint16 kMinKelvin = 273;
constexpr quint16 kMaxKelvin = 423;
constexpr quint8 kCriticalBits = 0x3C;   // bit 2..5
constexpr quint8 kWarningBits = 0x03;    // bit 0..1

} // namespace

NvmeSmartLog parseNvmeSmartLog(const unsigned char *log, int length)
{
    NvmeSmartLog result;
    if (log == nullptr || length < kNvmeLogLength) {
        return result;
    }

    result.criticalWarning = log[0];
    result.compositeKelvin = static_cast<quint16>(log[1]) | (static_cast<quint16>(log[2]) << 8);
    result.percentageUsed = log[5];
    result.isValid = true;
    return result;
}

std::optional<double> celsiusFromKelvin(quint16 kelvin)
{
    if (kelvin < kMinKelvin || kelvin > kMaxKelvin) {
        return std::nullopt;
    }
    return static_cast<double>(kelvin) - 273.15;
}

core::HealthState healthStateFromCriticalWarning(quint8 criticalWarning)
{
    if (criticalWarning == 0) {
        return core::HealthState::Good;
    }
    if ((criticalWarning & kCriticalBits) != 0) {
        return core::HealthState::Critical;
    }
    if ((criticalWarning & kWarningBits) != 0) {
        return core::HealthState::Warning;
    }
    // 仅保留位被置位：视为未知级别的告警，不当作 Good
    return core::HealthState::Warning;
}

std::optional<int> diskIndexFromPhysicalDiskInstance(const QString &instanceName)
{
    const QString trimmed = instanceName.trimmed();
    if (trimmed.isEmpty() || trimmed.startsWith(QLatin1Char('_'))) {
        return std::nullopt;
    }

    const QString prefix = trimmed.section(QLatin1Char(' '), 0, 0);
    bool ok = false;
    const int index = prefix.toInt(&ok);
    if (!ok || index < 0) {
        return std::nullopt;
    }
    return index;
}

} // namespace pulse::platform