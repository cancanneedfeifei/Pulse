#pragma once

#include <memory>
#include <optional>
#include <vector>

#include <QString>
#include <QtGlobal>

#include "platform/win/GpuEngineAggregator.h"
#include "platform/win/GpuEnumerator.h"

namespace pulse::platform {

/// PDH GPU 采集源：
///   - 使用率：`\GPU Engine(*)\Utilization Percentage`，按 LUID 聚合（见 GpuEngineAggregator）
///   - 显存  ：`\GPU Adapter Memory(<luid>)\Dedicated Usage`
class GpuPdhSource
{
public:
    GpuPdhSource();
    ~GpuPdhSource();

    GpuPdhSource(const GpuPdhSource &) = delete;
    GpuPdhSource &operator=(const GpuPdhSource &) = delete;

    bool initialize(const std::vector<GpuAdapterInfo> &adapters, QString *error);

    /// 采样一次。返回 false 表示本次尚无可信数据（首帧或刚重建计数器）。
    bool sample(std::vector<GpuEngineSample> *engines, QString *error);

    /// 指定 LUID 的专用显存占用（字节）；无有效计数器返回 nullopt。
    std::optional<quint64> dedicatedUsage(quint32 luidLow, quint32 luidHigh) const;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace pulse::platform