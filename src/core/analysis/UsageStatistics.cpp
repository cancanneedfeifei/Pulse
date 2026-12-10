#include "core/analysis/UsageStatistics.h"

namespace pulse::core {

std::optional<double> percentChangeFromMean(const HistorySeries &series,
                                            qint64 nowMs,
                                            qint64 windowMs,
                                            std::size_t minSamples)
{
    if (windowMs <= 0 || series.size() < minSamples || series.size() != series.timestampsMs.size()) {
        return std::nullopt;
    }

    const qint64 from = nowMs - windowMs;

    // 最新有效值：从尾部往前找第一个有数据的样本
    std::optional<double> current;
    for (std::size_t i = series.size(); i > 0; --i) {
        const std::size_t index = i - 1;
        if (series.values[index].has_value() && series.timestampsMs[index] >= from) {
            current = series.values[index];
            break;
        }
    }
    if (!current.has_value()) {
        return std::nullopt;
    }

    double sum = 0.0;
    std::size_t count = 0;
    for (std::size_t i = 0; i < series.size(); ++i) {
        if (series.timestampsMs[i] < from || series.timestampsMs[i] > nowMs) {
            continue;
        }
        if (!series.values[i].has_value()) {
            continue;
        }
        sum += *series.values[i];
        ++count;
    }

    if (count < minSamples) {
        return std::nullopt;
    }

    const double mean = sum / static_cast<double>(count);
    if (mean <= 0.0) {
        return std::nullopt;
    }
    return (*current - mean) / mean * 100.0;
}

} // namespace pulse::core
