#include "platform/win/NetworkAccumulator.h"

namespace pulse::platform {

bool NetworkAccumulator::update(quint32 key, double rxBytesPerSec, double txBytesPerSec,
                                qint64 nowMs, qint64 maxGapMs)
{
    const auto it = m_entries.find(key);
    if (it == m_entries.end()) {
        Entry entry;
        entry.lastMs = nowMs;
        m_entries[key] = entry;
        return false;   // 首帧只记录起点
    }

    Entry &entry = it->second;
    const qint64 gapMs = nowMs - entry.lastMs;
    if (gapMs <= 0 || gapMs > maxGapMs) {
        entry.lastMs = nowMs;   // 休眠/卡顿：丢弃该轮，不产生尖峰
        return false;
    }

    if (rxBytesPerSec < 0.0 || txBytesPerSec < 0.0) {
        entry.lastMs = nowMs;
        return false;
    }

    const double seconds = static_cast<double>(gapMs) / 1000.0;
    entry.sessionRx += static_cast<quint64>(rxBytesPerSec * seconds);
    entry.sessionTx += static_cast<quint64>(txBytesPerSec * seconds);
    entry.lastMs = nowMs;
    return true;
}

quint64 NetworkAccumulator::sessionRx(quint32 key) const
{
    const auto it = m_entries.find(key);
    return it == m_entries.end() ? 0 : it->second.sessionRx;
}

quint64 NetworkAccumulator::sessionTx(quint32 key) const
{
    const auto it = m_entries.find(key);
    return it == m_entries.end() ? 0 : it->second.sessionTx;
}

void NetworkAccumulator::retainOnly(const std::set<quint32> &alive)
{
    for (auto it = m_entries.begin(); it != m_entries.end();) {
        if (alive.count(it->first) == 0) {
            it = m_entries.erase(it);
        } else {
            ++it;
        }
    }
}

} // namespace pulse::platform