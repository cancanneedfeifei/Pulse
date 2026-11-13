#pragma once

#include <optional>
#include <utility>

#include <QString>

namespace pulse::core {

/// 指标可用性五态（AGENTS.md §6.2）。
enum class DataStatus {
    Loading,
    Available,
    Unavailable,
    Error,
    Stale,
};

/// 单个指标：值 + 状态 + 原因。
/// 不变式：value 有值 <=> status 为 Available 或 Stale。
template <typename T>
struct Metric {
    std::optional<T> value;
    DataStatus status = DataStatus::Loading;
    QString detail;

    /// 是否有值（历史行为，保持不变）。
    bool isAvailable() const noexcept { return value.has_value(); }

    /// 本轮是否采到了新数据；Stale（节流复用旧值）返回 false。
    bool isFresh() const noexcept { return status == DataStatus::Available; }

    static Metric available(T v)
    {
        Metric m;
        m.value = std::move(v);
        m.status = DataStatus::Available;
        return m;
    }

    static Metric unavailable(QString why = {})
    {
        Metric m;
        m.status = DataStatus::Unavailable;
        m.detail = std::move(why);
        return m;
    }

    static Metric loading()
    {
        Metric m;
        m.status = DataStatus::Loading;
        return m;
    }
};

} // namespace pulse::core
