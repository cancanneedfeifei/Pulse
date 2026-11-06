#pragma once

#include <optional>
#include <vector>

#include <QString>
#include <QtGlobal>

namespace pulse::platform {

/// PDH "GPU Engine" 的一个计数器实例（每个 进程 × 引擎 一条）。
struct GpuEngineSample {
    quint32 pid = 0;
    quint32 luidLow = 0;
    quint32 luidHigh = 0;
    quint32 phys = 0;
    int engineIndex = 0;
    QString engineType;   ///< "3D" / "Copy" / "VideoDecode" / ...
    double utilization = 0.0;
};

/// 解析实例名，如 pid_1234_luid_0x00000000_0x0001775b_phys_0_eng_0_engtype_3D
bool parseGpuEngineInstance(const QString &instanceName, GpuEngineSample *out);

/// 按 LUID 聚合使用率。
///
/// 语义（PDH GPU ENGINE AGGREGATE）：
///   1. 同一引擎类型下，跨进程相加（一个引擎被多个进程占用时总量才有意义）；
///   2. 不同引擎类型之间取最大值而不是相加——
///      3D 与 Copy 可同时跑满，相加会得到 200% 这种无意义值；
///   3. 结果封顶 100，仅供显示。
///
/// 返回 nullopt 表示该 LUID 没有任何有效样本（应显示 N/A，而不是 0%）。
std::optional<double> aggregateGpuUsage(const std::vector<GpuEngineSample> &samples,
                                        quint32 luidLow,
                                        quint32 luidHigh);

} // namespace pulse::platform