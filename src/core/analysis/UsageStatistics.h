#pragma once

#include <cstddef>
#include <optional>

#include <QtGlobal>

#include "core/model/HistorySeries.h"

namespace pulse::core {

/// 最新值与窗口均值的变化百分比：(current - mean) / mean * 100。
/// 样本不足、均值 <= 0、窗口内没有数据时返回 nullopt（UI 显式不显示，而不是显示 0%）。
std::optional<double> percentChangeFromMean(const HistorySeries &series,
                                            qint64 nowMs,
                                            qint64 windowMs,
                                            std::size_t minSamples = 5);

} // namespace pulse::core
