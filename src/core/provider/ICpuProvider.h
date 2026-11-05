#pragma once

#include <QString>

namespace pulse::core {

struct CpuInfo;

/// CPU 采集契约。实现位于 pulse_platform，UI 不感知。
class ICpuProvider
{
public:
    virtual ~ICpuProvider() = default;

    /// 打开 PDH 查询、读取静态信息（型号/核心数）。失败时写 error 并返回 false。
    virtual bool initialize(QString *error) = 0;

    /// 采样一次并填充 out；无法读取的指标必须置为 Unavailable，不得填 0。
    virtual void sample(CpuInfo &out) = 0;

    /// 用于日志与故障定位，如 "pdh" / "fake"。
    virtual QString name() const = 0;
};

} // namespace pulse::core