#pragma once

#include <QString>

namespace pulse::core {

/// 单位格式化。所有容量/速率换算只允许在这里发生。
QString formatBytes(quint64 bytes, int decimals = 1);
QString formatRate(double bytesPerSecond, int decimals = 1);
QString formatMhz(double mhz);
QString formatPercent(double percent, int decimals = 0);

} // namespace pulse::core