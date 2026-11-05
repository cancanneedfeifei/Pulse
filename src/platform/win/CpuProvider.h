#pragma once

#include <memory>

#include "core/provider/ICpuProvider.h"

namespace pulse::platform {

/// Windows CPU 采集：PDH 计数器 + 注册表静态信息 + 处理器拓扑。
/// 头文件不暴露任何 Win32 类型（实现细节在 Impl）。
class CpuProvider final : public core::ICpuProvider
{
public:
    CpuProvider();
    ~CpuProvider() override;

    bool initialize(QString *error) override;
    void sample(core::CpuInfo &out) override;
    QString name() const override;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace pulse::platform