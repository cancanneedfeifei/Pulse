#pragma once

#include <QString>

namespace pulse::core {

/// 系统代理地址解析（纯逻辑，便于单测）。
///
/// Windows 的 `ProxyServer` 可能是：
///   "127.0.0.1:7897"
///   "http=127.0.0.1:7897;https=127.0.0.1:7897"
///   "[::1]:7897"
/// 返回 false 表示无法解析出 host:port。
bool parseProxyEndpoint(const QString &raw, QString *host, quint16 *port);

} // namespace pulse::core
