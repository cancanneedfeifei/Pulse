#pragma once

#include <memory>

#include "core/provider/IGpuProvider.h"

namespace pulse::hardware {

/// NVIDIA 传感器后端：运行时动态加载 nvml.dll，不做链接期依赖、不随包分发。
/// 没有 NVIDIA 驱动时 initialize() 返回 false，其它 GPU 采集功能不受影响。
class NvmlBackend final : public core::IGpuSensorBackend
{
public:
    NvmlBackend();
    ~NvmlBackend() override;

    bool initialize(QString *error) override;
    bool readSensors(const QString &deviceName, core::GpuSensorReading *out) override;

    /// P3：优先按 PCI 位置匹配；无 PCI 身份时退回按名称匹配。
    bool readSensors(const core::GpuDeviceKey &key, core::GpuSensorReading *out) override;
    QString name() const override;

private:
    bool readDevice(void *device, core::GpuSensorReading *out);
    void releaseModule();

    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace pulse::hardware