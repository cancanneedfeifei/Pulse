#pragma once

#include <QString>

#include "core/startup/IAutoStart.h"

namespace pulse::platform {

/// 当前用户的开机自启启动项：HKCU\Software\Microsoft\Windows\CurrentVersion\Run 的 Pulse 值。
/// 只读写当前用户注册表，不需要管理员权限。
class AutoStart final : public core::IAutoStart
{
public:
    AutoStart();

    /// 测试用：改用独立的注册表子键（相对 HKEY_CURRENT_USER），避免触碰真实启动项。
    explicit AutoStart(QString runKey);

    bool isEnabled() const override;
    bool setEnabled(bool enabled, QString *error) override;

private:
    QString m_runKey;
};

} // namespace pulse::platform
