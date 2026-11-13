#pragma once

#include <memory>

#include "core/provider/IStorageProvider.h"

namespace pulse::platform {

/// Windows 磁盘采集：盘枚举 / 型号 / 介质类型 / 容量 / 卷映射 / PDH 读写速度。
/// 头文件不暴露 Win32 类型。
class StorageProvider final : public core::IStorageProvider
{
public:
    StorageProvider();
    ~StorageProvider() override;

    bool initialize(QString *error) override;
    void sample(std::vector<core::PhysicalDiskInfo> &disks,
                std::vector<core::VolumeInfo> &volumes) override;
    QString name() const override;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace pulse::platform