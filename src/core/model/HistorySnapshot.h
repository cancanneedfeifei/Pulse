#pragma once

#include <vector>

#include <QString>

#include "core/model/HistorySeries.h"
#include "core/model/SystemSnapshot.h"

namespace pulse::core {

/// GPU 设备稳定标识（与 GPU 页选择器一致）：VendorId:DeviceId:设备名。
inline QString gpuDeviceKey(const GpuInfo &gpu)
{
    return QStringLiteral("%1:%2:%3")
        .arg(static_cast<int>(gpu.vendorId))
        .arg(static_cast<int>(gpu.deviceId))
        .arg(gpu.name);
}

struct GpuHistoryEntry {
    QString deviceKey;
    HistorySeries usage;
};

/// 单块物理磁盘的读写历史（与存储页选择器一致，按 PhysicalDriveN 的 N 区分）。
struct DiskHistoryEntry {
    int diskIndex = 0;
    HistorySeries read;
    HistorySeries write;
};

/// 页面绘制曲线所需的纯数据；由 SnapshotStore 一次性构建，页面不直接访问缓存。
struct HistorySnapshot {
    HistorySeries cpuUsage;
    HistorySeries memoryUsage;
    HistorySeries netRx;
    HistorySeries netTx;
    HistorySeries diskRead;
    HistorySeries diskWrite;
    std::vector<GpuHistoryEntry> gpus;
    std::vector<DiskHistoryEntry> disks;

    const GpuHistoryEntry *gpu(const QString &deviceKey) const
    {
        for (const auto &entry : gpus) {
            if (entry.deviceKey == deviceKey) {
                return &entry;
            }
        }
        return nullptr;
    }

    const DiskHistoryEntry *disk(int diskIndex) const
    {
        for (const auto &entry : disks) {
            if (entry.diskIndex == diskIndex) {
                return &entry;
            }
        }
        return nullptr;
    }
};

} // namespace pulse::core