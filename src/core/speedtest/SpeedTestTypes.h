#pragma once

#include <QMetaType>
#include <QString>

#include "core/model/DataStatus.h"

namespace pulse::core {

/// 测速阶段（同时决定 UI 的进度文案）。
enum class SpeedTestPhase {
    Idle,
    Latency,
    Download,
    ParallelDownload,
    Upload,
    Finished,
};

/// 工作线程 → UI 的实时进度（不可变值类型）。
struct SpeedTestProgress {
    SpeedTestPhase phase = SpeedTestPhase::Idle;
    double bytesPerSec = 0.0;   ///< 当前阶段速率（B/s）；延迟阶段为 0
    double fraction = 0.0;      ///< 当前阶段进度 [0,1]
};

/// 一次测速的结果。不可用的指标保持 Unavailable + 原因，UI 一律显示 N/A。
/// 速率统一用 B/s（基础单位），换算成 MB/s 只允许发生在 core::format 里。
struct SpeedTestReport {
    Metric<double> latencyMs;
    Metric<double> downloadBytesPerSec;
    /// 多线程（4 条连接）并行下载的合计速率，更接近浏览器/下载器实际体验。
    Metric<double> parallelDownloadBytesPerSec;
    Metric<double> uploadBytesPerSec;

    QString latencyHost;   ///< 延迟/下行服务器（展示用主机名）
    QString uploadHost;    ///< 上行服务器
    QString error;         ///< 失败原因；空表示正常结束
    bool isCancelled = false;
};

} // namespace pulse::core

Q_DECLARE_METATYPE(pulse::core::SpeedTestProgress)
Q_DECLARE_METATYPE(pulse::core::SpeedTestReport)
