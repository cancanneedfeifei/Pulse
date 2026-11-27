#include "platform/win/WifiLink.h"

#include <cstring>

#include <windows.h>
#include <objbase.h>
#include <wlanapi.h>

namespace pulse::platform {
namespace {

/// wlanapi 句柄的 RAII。
struct WlanHandle {
    HANDLE h = nullptr;
    ~WlanHandle()
    {
        if (h != nullptr) {
            ::WlanCloseHandle(h, nullptr);
        }
    }
};

QString formatBssid(const DOT11_MAC_ADDRESS &mac)
{
    return QStringLiteral("%1:%2:%3:%4:%5:%6")
        .arg(mac[0], 2, 16, QLatin1Char('0'))
        .arg(mac[1], 2, 16, QLatin1Char('0'))
        .arg(mac[2], 2, 16, QLatin1Char('0'))
        .arg(mac[3], 2, 16, QLatin1Char('0'))
        .arg(mac[4], 2, 16, QLatin1Char('0'))
        .arg(mac[5], 2, 16, QLatin1Char('0'))
        .toUpper();
}

QString ssidToString(const DOT11_SSID &ssid)
{
    const int len = static_cast<int>(ssid.uSSIDLength);
    if (len <= 0 || len > static_cast<int>(sizeof(ssid.ucSSID))) {
        return QString();
    }
    return QString::fromUtf8(reinterpret_cast<const char *>(ssid.ucSSID), len);
}

QString radioTypeName(DOT11_PHY_TYPE phy)
{
    switch (phy) {
    case dot11_phy_type_ht:
        return QStringLiteral("802.11n");
    case dot11_phy_type_erp:
        return QStringLiteral("802.11g");
    case dot11_phy_type_ofdm:
        return QStringLiteral("802.11a");
    case dot11_phy_type_hrdsss:
        return QStringLiteral("802.11b");
    default:
        break;
    }
    // MinGW 的 windot11.h 只枚举到 ht(7)；vht=8 / he=9 / eht=10 按数值兜底。
    switch (static_cast<int>(phy)) {
    case 8:
        return QStringLiteral("802.11ac");
    case 9:
        return QStringLiteral("802.11ax");
    case 10:
        return QStringLiteral("802.11be");
    default:
        break;
    }
    return QString();
}

core::WifiBand bandFromFrequencyMHz(quint32 mhz)
{
    if (mhz >= 5925) {
        return core::WifiBand::Band6GHz;
    }
    if (mhz >= 3000) {
        return core::WifiBand::Band5GHz;
    }
    if (mhz >= 2400) {
        return core::WifiBand::Band2_4GHz;
    }
    return core::WifiBand::Unknown;
}

/// 拿不到中心频率时，用信道号兜底（6GHz 会误判为 2.4GHz，仅作降级路径）。
core::WifiBand bandFromChannel(quint32 channel)
{
    if (channel >= 32 && channel <= 196) {
        return core::WifiBand::Band5GHz;
    }
    if (channel >= 1 && channel <= 14) {
        return core::WifiBand::Band2_4GHz;
    }
    return core::WifiBand::Unknown;
}

/// 在当前接口的 BSS 列表里找到已连接的那个，取中心频率。
bool queryCenterFrequencyMHz(HANDLE handle,
                             const GUID &ifaceGuid,
                             const DOT11_MAC_ADDRESS &bssid,
                             quint32 *outMHz)
{
    PWLAN_BSS_LIST list = nullptr;
    if (::WlanGetNetworkBssList(handle, &ifaceGuid, nullptr, dot11_BSS_type_any, FALSE, nullptr, &list)
        != ERROR_SUCCESS) {
        return false;
    }

    bool found = false;
    for (DWORD i = 0; i < list->dwNumberOfItems; ++i) {
        const WLAN_BSS_ENTRY &entry = list->wlanBssEntries[i];
        if (std::memcmp(entry.dot11Bssid, bssid, sizeof(DOT11_MAC_ADDRESS)) != 0) {
            continue;
        }
        // ulChCenterFrequency 单位是 kHz。
        *outMHz = static_cast<quint32>(entry.ulChCenterFrequency / 1000u);
        found = true;
        break;
    }

    ::WlanFreeMemory(list);
    return found;
}

} // namespace

std::optional<WifiLinkInfo> WifiLink::query(QString *error)
{
    DWORD negotiated = 0;
    HANDLE raw = nullptr;
    const DWORD openResult = ::WlanOpenHandle(2, nullptr, &negotiated, &raw);
    if (openResult != ERROR_SUCCESS) {
        if (error != nullptr) {
            *error = QStringLiteral("WlanOpenHandle 失败，错误码 %1").arg(openResult);
        }
        return std::nullopt;
    }
    WlanHandle handle{raw};

    PWLAN_INTERFACE_INFO_LIST interfaces = nullptr;
    if (::WlanEnumInterfaces(handle.h, nullptr, &interfaces) != ERROR_SUCCESS) {
        if (error != nullptr) {
            *error = QStringLiteral("WlanEnumInterfaces 失败");
        }
        return std::nullopt;
    }

    WifiLinkInfo info;
    bool found = false;
    for (DWORD i = 0; i < interfaces->dwNumberOfItems && !found; ++i) {
        const WLAN_INTERFACE_INFO &iface = interfaces->InterfaceInfo[i];
        if (iface.isState != wlan_interface_state_connected) {
            continue;
        }

        DWORD size = 0;
        void *data = nullptr;
        if (::WlanQueryInterface(handle.h, &iface.InterfaceGuid, wlan_intf_opcode_current_connection,
                                 nullptr, &size, &data, nullptr)
            != ERROR_SUCCESS) {
            continue;
        }

        const auto *attrs = static_cast<const WLAN_CONNECTION_ATTRIBUTES *>(data);
        info.connected = true;
        info.ssid = ssidToString(attrs->wlanAssociationAttributes.dot11Ssid);
        info.bssid = formatBssid(attrs->wlanAssociationAttributes.dot11Bssid);
        info.profile = QString::fromWCharArray(attrs->strProfileName);
        info.radioType = radioTypeName(attrs->wlanAssociationAttributes.dot11PhyType);
        info.rxRateKbps = static_cast<quint32>(attrs->wlanAssociationAttributes.ulRxRate);
        info.txRateKbps = static_cast<quint32>(attrs->wlanAssociationAttributes.ulTxRate);
        info.signalQuality = static_cast<quint32>(attrs->wlanAssociationAttributes.wlanSignalQuality);

        DOT11_MAC_ADDRESS bssid;
        std::memcpy(bssid, attrs->wlanAssociationAttributes.dot11Bssid, sizeof(DOT11_MAC_ADDRESS));
        ::WlanFreeMemory(data);

        // 信道
        size = 0;
        data = nullptr;
        if (::WlanQueryInterface(handle.h, &iface.InterfaceGuid, wlan_intf_opcode_channel_number,
                                 nullptr, &size, &data, nullptr)
            == ERROR_SUCCESS) {
            info.channel = *static_cast<const ULONG *>(data);
            ::WlanFreeMemory(data);
        }

        // 频段：优先用中心频率，拿不到再用信道号兜底
        quint32 mhz = 0;
        if (queryCenterFrequencyMHz(handle.h, iface.InterfaceGuid, bssid, &mhz)) {
            info.centerFrequencyMHz = mhz;
            info.band = bandFromFrequencyMHz(mhz);
        }
        if (info.band == core::WifiBand::Unknown) {
            info.band = bandFromChannel(info.channel);
        }
        found = true;
    }

    ::WlanFreeMemory(interfaces);

    if (!found) {
        // 有无线网卡但没连上：返回未连接对象，供 UI 显示"未连接"。
        info.connected = false;
        return info;
    }
    return info;
}

bool WifiLink::isPreferredBand(const WifiLinkInfo &info)
{
    return core::isPreferredWifiBand(info.band);
}

} // namespace pulse::platform
