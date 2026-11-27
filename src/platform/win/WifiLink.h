#pragma once

// Wi-Fi 链路信息查询（Windows wlanapi）。
//
// 只读、无状态、失败返回 nullopt；由 NetworkProvider 按 5 秒降频调用后缓存进快照。
// 频段枚举定义在 core::WifiBand（SystemSnapshot.h），这里不再重复定义。

#include <optional>

#include <QString>
#include <QtGlobal>

#include "core/model/SystemSnapshot.h"

namespace pulse::platform {

struct WifiLinkInfo {
    bool connected = false;
    QString ssid;
    QString bssid;          ///< "AA:BB:CC:DD:EE:FF"，未知时为空
    QString profile;        ///< 当前连接使用的配置文件名（重连时要用）
    QString radioType;      ///< "802.11n" / "802.11ac" / "802.11ax"，未知时为空
    quint32 channel = 0;
    quint32 centerFrequencyMHz = 0;
    core::WifiBand band = core::WifiBand::Unknown;
    quint32 rxRateKbps = 0;     ///< 协商接收速率（不是实时吞吐）
    quint32 txRateKbps = 0;
    quint32 signalQuality = 0;  ///< 0..100
};

class WifiLink
{
public:
    /// 查询当前无线连接。无无线网卡 / 未连接时 connected=false。
    static std::optional<WifiLinkInfo> query(QString *error = nullptr);

    /// 5 GHz / 6 GHz 视为"优选频段"。
    static bool isPreferredBand(const WifiLinkInfo &info);
};

} // namespace pulse::platform
