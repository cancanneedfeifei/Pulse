#include "core/speedtest/ThroughputMeter.h"

#include <algorithm>

namespace pulse::core {

ThroughputMeter::ThroughputMeter(qint64 warmupMs)
    : m_warmupMs(std::max<qint64>(0, warmupMs))
{
}

void ThroughputMeter::reset()
{
    m_warmupDone = false;
    m_warmupAtMs = 0;
    m_warmupBytes = 0;
    m_elapsedMs = 0;
    m_bytes = 0;
}

void ThroughputMeter::observe(qint64 elapsedMs, qint64 bytes)
{
    m_elapsedMs = elapsedMs;
    m_bytes = bytes;

    if (!m_warmupDone && elapsedMs >= m_warmupMs) {
        m_warmupDone = true;
        m_warmupAtMs = elapsedMs;
        m_warmupBytes = bytes;
    }
}

double ThroughputMeter::bytesPerSecond() const
{
    // 稳态区间至少要 200 ms，否则噪声太大，退回全程平均
    constexpr qint64 kMinimumSteadyMs = 200;

    if (m_warmupDone) {
        const qint64 steadyMs = m_elapsedMs - m_warmupAtMs;
        const qint64 steadyBytes = m_bytes - m_warmupBytes;
        if (steadyMs >= kMinimumSteadyMs && steadyBytes > 0) {
            return static_cast<double>(steadyBytes) * 1000.0 / static_cast<double>(steadyMs);
        }
    }

    if (m_elapsedMs <= 0 || m_bytes <= 0) {
        return 0.0;
    }
    return static_cast<double>(m_bytes) * 1000.0 / static_cast<double>(m_elapsedMs);
}

} // namespace pulse::core
