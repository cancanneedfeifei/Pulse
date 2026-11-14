#pragma once

#include <memory>

#include "core/provider/IPowerProvider.h"

namespace pulse::platform {

/// Windows 电源采集：
///   - GetSystemPowerStatus：AC 状态、电量百分比、剩余时间
///   - Battery Class Driver IOCTL：容量 / 健康 / 循环次数 / 电压 / 功率
class PowerProvider final : public core::IPowerProvider
{
public:
    PowerProvider();
    ~PowerProvider() override;

    bool initialize(QString *error) override;
    void sample(core::PowerInfo &out) override;
    QString name() const override;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace pulse::platform