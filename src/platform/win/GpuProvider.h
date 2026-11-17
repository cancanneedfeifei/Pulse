#pragma once

#include <memory>
#include <vector>

#include "core/provider/IGpuProvider.h"

namespace pulse::platform {

/// GPU 采集组装：DXGI（枚举/型号/显存）+ PDH（使用率/显存占用）+ 可选的厂商后端。
/// 厂商后端为空或初始化失败时，通用能力照常工作，厂商专属指标为 N/A。
class GpuProvider final : public core::IGpuProvider
{
public:
    explicit GpuProvider(std::shared_ptr<core::IGpuSensorBackend> vendorBackend = nullptr);

    /// P2：多个厂商后端并列注册；初始化失败的会被跳过，不影响其它后端。
    explicit GpuProvider(std::vector<std::unique_ptr<core::IGpuSensorBackend>> vendorBackends);
    ~GpuProvider() override;

    bool initialize(QString *error) override;
    void sample(std::vector<core::GpuInfo> &out) override;
    QString name() const override;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace pulse::platform