#include "platform/win/NetworkDiagnostics.h"

// winsock2.h 必须在 windows.h 之前
#include <winsock2.h>
#include <ws2tcpip.h>

#include <windows.h>
#include <iphlpapi.h>

#include <mutex>

#include <QDateTime>

#include "core/net/ProxyEndpoint.h"

namespace pulse::platform {

namespace {

constexpr const wchar_t *kInternetSettings = L"Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings";
constexpr int kProxyConnectTimeoutMs = 200;

std::once_flag g_winsockOnce;
bool g_winsockReady = false;

bool ensureWinsock()
{
    std::call_once(g_winsockOnce, []() {
        WSADATA data{};
        g_winsockReady = (WSAStartup(MAKEWORD(2, 2), &data) == 0);
    });
    return g_winsockReady;
}

QString readStringValue(HKEY root, const wchar_t *subKey, const wchar_t *name)
{
    wchar_t buffer[512] = {};
    DWORD size = sizeof(buffer);
    DWORD type = 0;
    if (RegGetValueW(root, subKey, name, RRF_RT_REG_SZ, &type, buffer, &size) != ERROR_SUCCESS) {
        return {};
    }
    return QString::fromWCharArray(buffer);
}

DWORD readDwordValue(HKEY root, const wchar_t *subKey, const wchar_t *name)
{
    DWORD value = 0;
    DWORD size = sizeof(value);
    DWORD type = 0;
    if (RegGetValueW(root, subKey, name, RRF_RT_REG_DWORD, &type, &value, &size) != ERROR_SUCCESS) {
        return 0;
    }
    return value;
}

bool tcpReachable(const QString &host, quint16 port, int timeoutMs)
{
    if (!ensureWinsock()) {
        return false;
    }

    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo *result = nullptr;

    const QByteArray hostBytes = host.toUtf8();
    const QByteArray portBytes = QByteArray::number(port);
    if (getaddrinfo(hostBytes.constData(), portBytes.constData(), &hints, &result) != 0) {
        return false;
    }

    bool reachable = false;
    for (addrinfo *it = result; it != nullptr && !reachable; it = it->ai_next) {
        SOCKET socketHandle = socket(it->ai_family, it->ai_socktype, it->ai_protocol);
        if (socketHandle == INVALID_SOCKET) {
            continue;
        }

        u_long nonBlocking = 1;
        ioctlsocket(socketHandle, FIONBIO, &nonBlocking);

        const int rc = connect(socketHandle, it->ai_addr, static_cast<int>(it->ai_addrlen));
        if (rc == 0) {
            reachable = true;
        } else if (WSAGetLastError() == WSAEWOULDBLOCK) {
            fd_set writeSet;
            FD_ZERO(&writeSet);
            FD_SET(socketHandle, &writeSet);
            timeval timeout{};
            timeout.tv_sec = timeoutMs / 1000;
            timeout.tv_usec = (timeoutMs % 1000) * 1000;
            if (select(0, nullptr, &writeSet, nullptr, &timeout) > 0) {
                int socketError = 0;
                int length = sizeof(socketError);
                getsockopt(socketHandle, SOL_SOCKET, SO_ERROR,
                           reinterpret_cast<char *>(&socketError), &length);
                reachable = (socketError == 0);
            }
        }

        closesocket(socketHandle);
    }

    freeaddrinfo(result);
    return reachable;
}

QString defaultGatewayAddress(bool *hasRoute)
{
    if (hasRoute != nullptr) {
        *hasRoute = false;
    }

    SOCKADDR_INET destination{};
    destination.si_family = AF_INET;
    destination.Ipv4.sin_addr.s_addr = INADDR_ANY;

    MIB_IPFORWARD_ROW2 row{};
    SOCKADDR_INET source{};
    if (GetBestRoute2(nullptr, 0, nullptr, &destination, 0, &row, &source) != NO_ERROR) {
        return {};
    }

    wchar_t text[INET6_ADDRSTRLEN] = {};
    const SOCKADDR_INET &nextHop = row.NextHop;
    if (nextHop.si_family == AF_INET) {
        if (InetNtopW(AF_INET, &nextHop.Ipv4.sin_addr, text, INET6_ADDRSTRLEN) == nullptr) {
            return {};
        }
    } else if (nextHop.si_family == AF_INET6) {
        if (InetNtopW(AF_INET6, &nextHop.Ipv6.sin6_addr, text, INET6_ADDRSTRLEN) == nullptr) {
            return {};
        }
    } else {
        return {};
    }

    const QString address = QString::fromWCharArray(text);
    if (address.isEmpty() || address == QLatin1String("0.0.0.0") || address == QLatin1String("::")) {
        return {};
    }
    if (hasRoute != nullptr) {
        *hasRoute = true;
    }
    return address;
}

} // namespace

core::ProxyMode NetworkDiagnostics::proxyMode()
{
    const QString autoConfig = readStringValue(HKEY_CURRENT_USER, kInternetSettings, L"AutoConfigURL");
    if (!autoConfig.isEmpty()) {
        return core::ProxyMode::AutoConfig;
    }
    const DWORD enabled = readDwordValue(HKEY_CURRENT_USER, kInternetSettings, L"ProxyEnable");
    const QString server = readStringValue(HKEY_CURRENT_USER, kInternetSettings, L"ProxyServer");
    if (enabled != 0 && !server.isEmpty()) {
        return core::ProxyMode::Manual;
    }
    return core::ProxyMode::Disabled;
}

core::ConnectivityInfo NetworkDiagnostics::probe()
{
    core::ConnectivityInfo info;
    info.checkedAtMs = QDateTime::currentMSecsSinceEpoch();

    const QString autoConfig = readStringValue(HKEY_CURRENT_USER, kInternetSettings, L"AutoConfigURL");
    const DWORD enabled = readDwordValue(HKEY_CURRENT_USER, kInternetSettings, L"ProxyEnable");
    const QString server = readStringValue(HKEY_CURRENT_USER, kInternetSettings, L"ProxyServer");

    if (!autoConfig.isEmpty()) {
        info.proxyMode = core::ProxyMode::AutoConfig;
    } else if (enabled != 0 && !server.isEmpty()) {
        info.proxyMode = core::ProxyMode::Manual;
        info.proxyServer = server;

        QString host;
        quint16 port = 0;
        if (core::parseProxyEndpoint(server, &host, &port)) {
            info.proxyReachable = tcpReachable(host, port, kProxyConnectTimeoutMs);
        }
    }

    info.gatewayAddress = defaultGatewayAddress(&info.hasDefaultRoute);
    return info;
}

} // namespace pulse::platform
