#include "platform/win/WifiSwitcher.h"

#include <cstring>

#include <QThread>

#include <windows.h>
#include <objbase.h>
#include <wlanapi.h>

namespace pulse::platform {
namespace {

struct WlanHandle {
    HANDLE h = nullptr;
    ~WlanHandle()
    {
        if (h != nullptr) {
            ::WlanCloseHandle(h, nullptr);
        }
    }
};

// 注意：MinGW 的 windot11.h 把 DOT11_BSSID_LIST.BSSIDs 错定义成了裸 MAC 数组，
// 而 Windows 运行时（WlanConnect）期望的是 DOT11_BSSID_ENTRY 数组。
// 这里按真实布局自定义结构，最后 reinterpret_cast 成 PDOT11_BSSID_LIST 传给 API。
struct DesiredBssidEntry {
    ULONG uLinkQuality;
    DOT11_MAC_ADDRESS dot11Bssid;
    DOT11_BSS_TYPE dot11BssType;
};

struct DesiredBssidList {
    NDIS_OBJECT_HEADER Header;
    ULONG uNumOfEntries;
    ULONG uTotalNumOfEntries;
    DesiredBssidEntry Entries[1];
};

bool ssidEquals(const DOT11_SSID &a, const DOT11_SSID &b)
{
    return a.uSSIDLength == b.uSSIDLength
           && std::memcmp(a.ucSSID, b.ucSSID, a.uSSIDLength) == 0;
}

/// 找一个"同 SSID 且频段 >= 3000MHz"里信号最好的 BSSID。
/// MinGW 头里 WLAN_BSS_ENTRY 的信号字段叫 uLinkQuality（MS SDK 叫 wlanSignalQuality）。
bool findPreferredBssid(HANDLE handle,
                        const GUID &ifaceGuid,
                        const DOT11_SSID &targetSsid,
                        DesiredBssidEntry *outEntry)
{
    PWLAN_BSS_LIST list = nullptr;
    if (::WlanGetNetworkBssList(handle, &ifaceGuid, nullptr, dot11_BSS_type_any, FALSE, nullptr, &list)
        != ERROR_SUCCESS) {
        return false;
    }

    bool found = false;
    ULONG bestSignal = 0;
    for (DWORD i = 0; i < list->dwNumberOfItems; ++i) {
        const WLAN_BSS_ENTRY &entry = list->wlanBssEntries[i];
        if (!ssidEquals(entry.dot11Ssid, targetSsid)) {
            continue;
        }
        const ULONG mhz = static_cast<ULONG>(entry.ulChCenterFrequency / 1000u);
        if (mhz < 3000) {   // 2.4GHz，跳过
            continue;
        }
        if (!found || entry.uLinkQuality > bestSignal) {
            bestSignal = entry.uLinkQuality;
            std::memset(outEntry, 0, sizeof(*outEntry));
            std::memcpy(outEntry->dot11Bssid, entry.dot11Bssid, sizeof(DOT11_MAC_ADDRESS));
            outEntry->dot11BssType = entry.dot11BssType;
            outEntry->uLinkQuality = entry.uLinkQuality;
            found = true;
        }
    }

    ::WlanFreeMemory(list);
    return found;
}

/// 查接口当前是否 connected（查询失败一律视为未连接）。
bool isConnected(HANDLE handle, const GUID &ifaceGuid)
{
    DWORD size = 0;
    void *data = nullptr;
    const DWORD rc = ::WlanQueryInterface(handle, &ifaceGuid, wlan_intf_opcode_current_connection,
                                          nullptr, &size, &data, nullptr);
    if (rc != ERROR_SUCCESS) {
        return false;
    }
    const auto *attrs = static_cast<const WLAN_CONNECTION_ATTRIBUTES *>(data);
    const bool connected = attrs->isState == wlan_interface_state_connected;
    ::WlanFreeMemory(data);
    return connected;
}

bool waitForState(HANDLE handle, const GUID &ifaceGuid, bool wantConnected, int timeoutMs)
{
    const int stepMs = 250;
    for (int waited = 0; waited <= timeoutMs; waited += stepMs) {
        if (isConnected(handle, ifaceGuid) == wantConnected) {
            return true;
        }
        QThread::msleep(static_cast<unsigned long>(stepMs));
    }
    return false;
}

/// 取当前连接用的 SSID 与配置文件名。
bool currentTarget(HANDLE handle, const GUID &ifaceGuid, DOT11_SSID *ssid, QString *profile)
{
    DWORD size = 0;
    void *data = nullptr;
    if (::WlanQueryInterface(handle, &ifaceGuid, wlan_intf_opcode_current_connection, nullptr, &size,
                             &data, nullptr)
        != ERROR_SUCCESS) {
        return false;
    }
    const auto *attrs = static_cast<const WLAN_CONNECTION_ATTRIBUTES *>(data);
    *ssid = attrs->wlanAssociationAttributes.dot11Ssid;
    *profile = QString::fromWCharArray(attrs->strProfileName);
    ::WlanFreeMemory(data);
    return true;
}

} // namespace

WifiSwitcher::Result WifiSwitcher::switchToPreferredBand(int maxAttempts, int connectTimeoutMs)
{
    Result result;

    const auto before = WifiLink::query();
    if (!before.has_value()) {
        result.message = QStringLiteral("读不到无线网卡状态");
        return result;
    }
    result.before = *before;
    if (!before->connected) {
        result.message = QStringLiteral("当前未连接 Wi-Fi");
        return result;
    }
    if (WifiLink::isPreferredBand(*before)) {
        result.ok = true;
        result.alreadyPreferred = true;
        result.after = *before;
        result.message =
            QStringLiteral("已经在 %1，无需切换").arg(core::wifiBandName(before->band));
        return result;
    }

    DWORD negotiated = 0;
    HANDLE raw = nullptr;
    if (::WlanOpenHandle(2, nullptr, &negotiated, &raw) != ERROR_SUCCESS) {
        result.message = QStringLiteral("WlanOpenHandle 失败");
        return result;
    }
    WlanHandle handle{raw};

    PWLAN_INTERFACE_INFO_LIST interfaces = nullptr;
    if (::WlanEnumInterfaces(handle.h, nullptr, &interfaces) != ERROR_SUCCESS) {
        result.message = QStringLiteral("WlanEnumInterfaces 失败");
        return result;
    }

    GUID ifaceGuid = {};
    bool haveIface = false;
    for (DWORD i = 0; i < interfaces->dwNumberOfItems; ++i) {
        if (interfaces->InterfaceInfo[i].isState == wlan_interface_state_connected) {
            ifaceGuid = interfaces->InterfaceInfo[i].InterfaceGuid;
            haveIface = true;
            break;
        }
    }
    ::WlanFreeMemory(interfaces);
    if (!haveIface) {
        result.message = QStringLiteral("找不到已连接的无线接口");
        return result;
    }

    DOT11_SSID targetSsid = {};
    QString profile;
    if (!currentTarget(handle.h, ifaceGuid, &targetSsid, &profile)) {
        result.message = QStringLiteral("读取当前连接信息失败");
        return result;
    }

    DesiredBssidEntry desired = {};
    if (!findPreferredBssid(handle.h, ifaceGuid, targetSsid, &desired)) {
        result.message = QStringLiteral("周围没有该 SSID 的 5GHz/6GHz 信号（路由器可能没开 5G）");
        return result;
    }

    DesiredBssidList bssidList = {};
    bssidList.Header.Type = NDIS_OBJECT_TYPE_DEFAULT;
    bssidList.Header.Revision = DOT11_BSSID_LIST_REVISION_1;
    bssidList.Header.Size = sizeof(DesiredBssidList);
    bssidList.uNumOfEntries = 1;
    bssidList.uTotalNumOfEntries = 1;
    bssidList.Entries[0] = desired;

    for (int attempt = 1; attempt <= maxAttempts; ++attempt) {
        ::WlanDisconnect(handle.h, &ifaceGuid, nullptr);
        waitForState(handle.h, ifaceGuid, false, 4000);

        WLAN_CONNECTION_PARAMETERS params = {};
        params.wlanConnectionMode = wlan_connection_mode_profile;
        params.strProfile = reinterpret_cast<LPCWSTR>(profile.utf16());
        params.pDesiredBssidList = reinterpret_cast<PDOT11_BSSID_LIST>(&bssidList);
        params.dot11BssType = dot11_BSS_type_infrastructure;

        const DWORD rc = ::WlanConnect(handle.h, &ifaceGuid, &params, nullptr);
        if (rc != ERROR_SUCCESS) {
            result.message = QStringLiteral("WlanConnect 失败，错误码 %1").arg(rc);
            continue;
        }

        if (!waitForState(handle.h, ifaceGuid, true, connectTimeoutMs)) {
            result.message = QStringLiteral("重连超时");
            continue;
        }

        const auto after = WifiLink::query();
        if (after.has_value()) {
            result.after = *after;
            if (WifiLink::isPreferredBand(*after)) {
                result.ok = true;
                result.message = QStringLiteral("已切到 %1（信道 %2，%3 Mbps）")
                                     .arg(core::wifiBandName(after->band))
                                     .arg(after->channel)
                                     .arg(after->rxRateKbps / 1000);
                return result;
            }
        }
        result.message = QStringLiteral("第 %1 次尝试后仍在 %2")
                             .arg(attempt)
                             .arg(core::wifiBandName(result.after.band));
    }

    return result;
}

} // namespace pulse::platform
