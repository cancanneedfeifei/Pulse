#pragma once

#include <deque>
#include <optional>
#include <vector>

#include <QObject>

#include "core/model/HistorySnapshot.h"
#include "core/model/HistorySeries.h"
#include "core/model/SystemSnapshot.h"

namespace pulse::core {

/// 有界环形历史缓存。容量固定，写入即覆盖最旧样本。
class SnapshotStore : public QObject
{
    Q_OBJECT

public:
    static constexpr int kDefaultCapacity = 300;

    explicit SnapshotStore(int capacity = kDefaultCapacity, QObject *parent = nullptr);

    int capacity() const { return m_capacity; }
    int count() const { return static_cast<int>(m_history.size()); }
    bool isEmpty() const { return m_history.empty(); }

    /// 追加一份快照；超过容量时丢弃最旧样本。
    void append(const SystemSnapshot &snapshot);

    const std::deque<SystemSnapshot> &history() const { return m_history; }
    std::optional<SystemSnapshot> latest() const;

    /// 供曲线使用：按时间顺序提取 CPU 使用率，缺失点保留为 nullopt（断线）。
    std::vector<std::optional<double>> cpuUsageSeries() const;
    std::vector<std::optional<double>> memoryUsageSeries() const;

    /// 汇总所有物理网卡的实时速率（B/s），无可用值的帧保留 nullopt（断线）。
    std::vector<std::optional<double>> networkRxSeries() const;
    std::vector<std::optional<double>> networkTxSeries() const;

    // ---- F1：带时间戳的历史序列（供实时曲线使用）----
    HistorySeries cpuUsageHistory() const;
    HistorySeries memoryUsageHistory() const;
    HistorySeries networkRxHistory() const;
    HistorySeries networkTxHistory() const;
    HistorySeries diskReadHistory() const;
    HistorySeries diskWriteHistory() const;
    /// 单块物理磁盘（PhysicalDriveN 的 N）的读写历史。
    HistorySeries diskReadHistory(int diskIndex) const;
    HistorySeries diskWriteHistory(int diskIndex) const;
    HistorySeries gpuUsageHistory(const QString &deviceKey) const;

    /// 一次性构建页面所需的全部历史（含每块 GPU / 物理磁盘的条目）。
    HistorySnapshot historySnapshot() const;

signals:
    void snapshotAppended(const pulse::core::SystemSnapshot &snapshot);

private:
    int m_capacity = kDefaultCapacity;
    std::deque<SystemSnapshot> m_history;
};

} // namespace pulse::core