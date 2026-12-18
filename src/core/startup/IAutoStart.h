#pragma once

#include <QString>

namespace pulse::core {

/// 开机自启注册契约。实现位于 pulse_platform（当前用户的登录启动项），UI 不感知。
class IAutoStart
{
public:
    virtual ~IAutoStart() = default;

    /// 当前用户的启动项是否指向本程序。只读，不修改注册表。
    virtual bool isEnabled() const = 0;

    /// 启用或停用开机自启。失败时返回 false，并在 error 中写入原因（若提供）。
    virtual bool setEnabled(bool enabled, QString *error) = 0;
};

} // namespace pulse::core
