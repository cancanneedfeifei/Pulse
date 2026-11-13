#pragma once

#include <vector>

#include <QString>

#include "core/model/SystemSnapshot.h"

namespace pulse::core {

/// 磁盘采集契约。实现在 pulse_platform；温度/健康由实现按能力填充。
class IStorageProvider
{
public:
    virtual ~IStorageProvider() = default;

    virtual bool initialize(QString *error) = 0;

    /// 采样一次：物理盘与逻辑卷分别输出（跨盘卷只出现在 volumes 中一次）。
    virtual void sample(std::vector<PhysicalDiskInfo> &disks, std::vector<VolumeInfo> &volumes) = 0;

    virtual QString name() const = 0;
};

} // namespace pulse::core