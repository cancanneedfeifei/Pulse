#pragma once

#include <QString>

namespace pulse::core {

/// 单位格式化。所有容量/速率换算只允许在这里发生。
/// 数值 + 单位的拆分形式，供需要分别渲染数值与单位的控件使用。
struct UnitValue {
    double value = 0.0;
    QString unit;
    int decimals = 0;
};

UnitValue splitBytes(quint64 bytes);
UnitValue splitRate(double bytesPerSecond);

/// 固定以 MB/s 表示（1 MB = 1024 KB），不自动升降单位；测速结果用这个口径。
UnitValue splitMegabytesPerSecond(double bytesPerSecond);

QString formatBytes(quint64 bytes, int decimals = 1);
QString formatRate(double bytesPerSecond, int decimals = 1);
QString formatMhz(double mhz);
QString formatPercent(double percent, int decimals = 0);

} // namespace pulse::core