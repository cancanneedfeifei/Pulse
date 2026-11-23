#include "core/store/SnapshotStore.h"

#include <algorithm>

namespace pulse::core {

SnapshotStore::SnapshotStore(int capacity, QObject *parent)
    : QObject(parent)
    , m_capacity(std::max(1, capacity))
{
}

void SnapshotStore::append(const SystemSnapshot &snapshot)
{
    m_history.push_back(snapshot);
    while (static_cast<int>(m_history.size()) > m_capacity) {
        m_history.pop_front();
    }
    emit snapshotAppended(snapshot);
}

std::optional<SystemSnapshot> SnapshotStore::latest() const
{
    if (m_history.empty()) {
        return std::nullopt;
    }
    return m_history.back();
}

std::vector<std::optional<double>> SnapshotStore::cpuUsageSeries() const
{
    std::vector<std::optional<double>> series;
    series.reserve(m_history.size());
    for (const auto &snapshot : m_history) {
        series.push_back(snapshot.cpu.usagePercent.value);
    }
    return series;
}

namespace {

std::vector<std::optional<double>> sumNetworkSeries(
    const std::deque<pulse::core::SystemSnapshot> &history, bool received)
{
    std::vector<std::optional<double>> series;
    series.reserve(history.size());
    for (const auto &snapshot : history) {
        double sum = 0.0;
        bool any = false;
        for (const auto &nic : snapshot.network) {
            const auto &metric = received ? nic.rxBytesPerSec : nic.txBytesPerSec;
            if (metric.value.has_value()) {
                sum += *metric.value;
                any = true;
            }
        }
        series.push_back(any ? std::optional<double>(sum) : std::nullopt);
    }
    return series;
}

} // namespace

std::vector<std::optional<double>> SnapshotStore::networkRxSeries() const
{
    return sumNetworkSeries(m_history, true);
}

std::vector<std::optional<double>> SnapshotStore::networkTxSeries() const
{
    return sumNetworkSeries(m_history, false);
}

std::vector<std::optional<double>> SnapshotStore::memoryUsageSeries() const
{
    std::vector<std::optional<double>> series;
    series.reserve(m_history.size());
    for (const auto &snapshot : m_history) {
        series.push_back(snapshot.memory.usagePercent.value);
    }
    return series;
}


namespace {

template <typename Extractor>
pulse::core::HistorySeries buildSeries(const std::deque<pulse::core::SystemSnapshot> &history,
                                       Extractor extract)
{
    pulse::core::HistorySeries series;
    series.timestampsMs.reserve(history.size());
    series.values.reserve(history.size());
    for (const auto &snapshot : history) {
        series.timestampsMs.push_back(snapshot.timestampMs);
        series.values.push_back(extract(snapshot));
    }
    return series;
}

const pulse::core::GpuInfo *findGpu(const pulse::core::SystemSnapshot &snapshot,
                                    const QString &deviceKey)
{
    for (const auto &gpu : snapshot.gpus) {
        if (pulse::core::gpuDeviceKey(gpu) == deviceKey) {
            return &gpu;
        }
    }
    return nullptr;
}

} // namespace

pulse::core::HistorySeries SnapshotStore::cpuUsageHistory() const
{
    return buildSeries(m_history, [](const pulse::core::SystemSnapshot &snapshot) {
        return snapshot.cpu.usagePercent.value;
    });
}

pulse::core::HistorySeries SnapshotStore::memoryUsageHistory() const
{
    return buildSeries(m_history, [](const pulse::core::SystemSnapshot &snapshot) {
        return snapshot.memory.usagePercent.value;
    });
}

pulse::core::HistorySeries SnapshotStore::networkRxHistory() const
{
    return buildSeries(m_history, [](const pulse::core::SystemSnapshot &snapshot) {
        double sum = 0.0;
        bool any = false;
        for (const auto &nic : snapshot.network) {
            if (nic.rxBytesPerSec.value.has_value()) {
                sum += *nic.rxBytesPerSec.value;
                any = true;
            }
        }
        return any ? std::optional<double>(sum) : std::nullopt;
    });
}

pulse::core::HistorySeries SnapshotStore::networkTxHistory() const
{
    return buildSeries(m_history, [](const pulse::core::SystemSnapshot &snapshot) {
        double sum = 0.0;
        bool any = false;
        for (const auto &nic : snapshot.network) {
            if (nic.txBytesPerSec.value.has_value()) {
                sum += *nic.txBytesPerSec.value;
                any = true;
            }
        }
        return any ? std::optional<double>(sum) : std::nullopt;
    });
}

pulse::core::HistorySeries SnapshotStore::diskReadHistory() const
{
    return buildSeries(m_history, [](const pulse::core::SystemSnapshot &snapshot) {
        double sum = 0.0;
        bool any = false;
        for (const auto &disk : snapshot.physicalDisks) {
            if (disk.readBytesPerSec.value.has_value()) {
                sum += *disk.readBytesPerSec.value;
                any = true;
            }
        }
        return any ? std::optional<double>(sum) : std::nullopt;
    });
}

pulse::core::HistorySeries SnapshotStore::diskWriteHistory() const
{
    return buildSeries(m_history, [](const pulse::core::SystemSnapshot &snapshot) {
        double sum = 0.0;
        bool any = false;
        for (const auto &disk : snapshot.physicalDisks) {
            if (disk.writeBytesPerSec.value.has_value()) {
                sum += *disk.writeBytesPerSec.value;
                any = true;
            }
        }
        return any ? std::optional<double>(sum) : std::nullopt;
    });
}

pulse::core::HistorySeries SnapshotStore::diskReadHistory(int diskIndex) const
{
    return buildSeries(m_history, [diskIndex](const pulse::core::SystemSnapshot &snapshot) {
        for (const auto &disk : snapshot.physicalDisks) {
            if (disk.index == diskIndex) {
                return disk.readBytesPerSec.value;
            }
        }
        return std::optional<double>();
    });
}

pulse::core::HistorySeries SnapshotStore::diskWriteHistory(int diskIndex) const
{
    return buildSeries(m_history, [diskIndex](const pulse::core::SystemSnapshot &snapshot) {
        for (const auto &disk : snapshot.physicalDisks) {
            if (disk.index == diskIndex) {
                return disk.writeBytesPerSec.value;
            }
        }
        return std::optional<double>();
    });
}

pulse::core::HistorySeries SnapshotStore::gpuUsageHistory(const QString &deviceKey) const
{
    return buildSeries(m_history, [&deviceKey](const pulse::core::SystemSnapshot &snapshot) {
        const auto *gpu = findGpu(snapshot, deviceKey);
        return gpu != nullptr ? gpu->usagePercent.value : std::optional<double>();
    });
}

pulse::core::HistorySnapshot SnapshotStore::historySnapshot() const
{
    pulse::core::HistorySnapshot out;
    out.cpuUsage = cpuUsageHistory();
    out.memoryUsage = memoryUsageHistory();
    out.netRx = networkRxHistory();
    out.netTx = networkTxHistory();
    out.diskRead = diskReadHistory();
    out.diskWrite = diskWriteHistory();

    if (m_history.empty()) {
        return out;
    }

    // 设备集合以最新一帧为准；历史中间消失的帧自然形成断线
    for (const auto &gpu : m_history.back().gpus) {
        const QString key = pulse::core::gpuDeviceKey(gpu);
        bool duplicated = false;
        for (const auto &entry : out.gpus) {
            if (entry.deviceKey == key) {
                duplicated = true;
                break;
            }
        }
        if (duplicated) {
            continue;
        }

        pulse::core::GpuHistoryEntry entry;
        entry.deviceKey = key;
        entry.usage = gpuUsageHistory(key);
        out.gpus.push_back(std::move(entry));
    }

    // 磁盘集合同样以最新一帧为准；拔掉的盘其历史条目自然消失（曲线随之清空）
    for (const auto &disk : m_history.back().physicalDisks) {
        bool duplicated = false;
        for (const auto &entry : out.disks) {
            if (entry.diskIndex == disk.index) {
                duplicated = true;
                break;
            }
        }
        if (duplicated) {
            continue;
        }

        pulse::core::DiskHistoryEntry entry;
        entry.diskIndex = disk.index;
        entry.read = diskReadHistory(disk.index);
        entry.write = diskWriteHistory(disk.index);
        out.disks.push_back(std::move(entry));
    }

    return out;
}
} // namespace pulse::core