#pragma once

#include <QtGlobal>

namespace pulse::core {

/// 吞吐量统计：跳过 TCP 慢启动窗口，只用稳态区间的增量算速率。
/// 纯计算、无 IO，便于离线单测。
class ThroughputMeter
{
public:
    explicit ThroughputMeter(qint64 warmupMs = 1200);

    void reset();

    /// 记录“累计传输字节数”在 elapsedMs 时刻的最新值（elapsedMs 单调递增）。
    void observe(qint64 elapsedMs, qint64 bytes);

    /// 稳态速率（B/s）；样本不足时退化为全程平均；无样本时为 0。
    double bytesPerSecond() const;

    qint64 bytes() const { return m_bytes; }
    qint64 elapsedMs() const { return m_elapsedMs; }
    bool reachedWarmup() const { return m_warmupDone; }

private:
    qint64 m_warmupMs = 1200;
    bool m_warmupDone = false;
    qint64 m_warmupAtMs = 0;
    qint64 m_warmupBytes = 0;
    qint64 m_elapsedMs = 0;
    qint64 m_bytes = 0;
};

} // namespace pulse::core
