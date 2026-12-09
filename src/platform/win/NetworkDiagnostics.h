#pragma once

#include <QString>

#include "core/model/SystemSnapshot.h"

namespace pulse::platform {

/// 系统代理与默认路由探测（只读，不发起外网请求）。
class NetworkDiagnostics
{
public:
    /// 读取 HKCU\...\Internet Settings 的代理配置。
    static core::ProxyMode proxyMode();

    /// 探测一次连接状态：代理开关 + 代理端口 TCP 可达性 + 默认网关。
    /// 阻塞上限约 200 ms（仅 TCP 连接测试），调用方不得在 UI 线程使用。
    static core::ConnectivityInfo probe();
};

} // namespace pulse::platform
