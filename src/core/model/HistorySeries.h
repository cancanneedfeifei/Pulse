#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include <QtGlobal>

namespace pulse::core {

/// 一条历史序列：时间戳与值一一对应；nullopt 表示该帧无数据（曲线断线，不插值）。
struct HistorySeries {
    std::vector<qint64> timestampsMs;
    std::vector<std::optional<double>> values;

    bool isEmpty() const { return values.empty(); }
    std::size_t size() const { return values.size(); }

    /// 按真实时间戳截取 [nowMs - windowMs, nowMs]；输入需按时间升序。
    HistorySeries window(qint64 nowMs, qint64 windowMs) const
    {
        HistorySeries out;
        if (windowMs <= 0) {
            return out;
        }
        const qint64 from = nowMs - windowMs;
        for (std::size_t i = 0; i < values.size(); ++i) {
            if (timestampsMs.at(i) < from) {
                continue;
            }
            out.timestampsMs.push_back(timestampsMs.at(i));
            out.values.push_back(values.at(i));
        }
        return out;
    }
};

} // namespace pulse::core