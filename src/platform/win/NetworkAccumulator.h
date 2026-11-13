#pragma once

#include <map>
#include <set>

#include <QtGlobal>

namespace pulse::platform {

/// 由"实时速率 × 采样间隔"积分出本程序会话累计（纯逻辑，可单测）。
class NetworkAccumulator
{
public:
    /// 返回 false 表示本轮不可积分（首帧 / 间隔非法 / 间隔过长），此时不改变累计。
    bool update(quint32 key, double rxBytesPerSec, double txBytesPerSec, qint64 nowMs,
                qint64 maxGapMs = 5000);

    quint64 sessionRx(quint32 key) const;
    quint64 sessionTx(quint32 key) const;

    /// 移除本轮未出现的接口；其累计随之丢弃，不并入其它接口。
    void retainOnly(const std::set<quint32> &alive);

private:
    struct Entry {
        qint64 lastMs = 0;
        quint64 sessionRx = 0;
        quint64 sessionTx = 0;
    };

    std::map<quint32, Entry> m_entries;
};

} // namespace pulse::platform