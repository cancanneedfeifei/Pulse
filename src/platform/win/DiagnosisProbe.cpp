#include "platform/win/DiagnosisProbe.h"

#include <QByteArray>
#include <QDateTime>
#include <QElapsedTimer>
#include <QFile>
#include <QHash>
#include <QMap>
#include <QRegularExpression>
#include <QThread>
#include <QtEndian>

#include <algorithm>
#include <climits>
#include <mutex>
#include <vector>

#include <winsock2.h>
#include <ws2tcpip.h>

#include <windows.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <icmpapi.h>
#include <mstcpip.h>
#include <winsvc.h>
#include <wlanapi.h>

namespace pulse::platform {
namespace {

constexpr quint16 kDnsPort = 53;

void ensureWinsock()
{
    static std::once_flag flag;
    std::call_once(flag, [] {
        WSADATA data{};
        WSAStartup(MAKEWORD(2, 2), &data);
    });
}

QByteArray buildDnsQuery(quint16 id, const QString &host)
{
    QByteArray packet;
    packet.append(static_cast<char>((id >> 8) & 0xFF));
    packet.append(static_cast<char>(id & 0xFF));
    packet.append('\x01');   // flags: recursion desired
    packet.append('\x00');
    packet.append('\x00');   // qdcount = 1
    packet.append('\x01');
    packet.append('\x00');   // ancount
    packet.append('\x00');
    packet.append('\x00');   // nscount
    packet.append('\x00');
    packet.append('\x00');   // arcount
    packet.append('\x00');

    const QByteArray utf8 = host.toUtf8();
    QByteArray label;
    for (char ch : utf8) {
        if (ch == '.') {
            if (!label.isEmpty()) {
                packet.append(static_cast<char>(label.size()));
                packet.append(label);
                label.clear();
            }
        } else {
            label.append(ch);
        }
    }
    if (!label.isEmpty()) {
        packet.append(static_cast<char>(label.size()));
        packet.append(label);
    }
    packet.append('\x00');   // end of name
    packet.append('\x00');
    packet.append('\x01');   // type A
    packet.append('\x00');
    packet.append('\x01');   // class IN
    return packet;
}

/// 跳过一个（可能是压缩指针的）域名，返回下一个字段的偏移。
int skipDnsName(const QByteArray &data, int offset)
{
    while (offset < data.size()) {
        const auto length = static_cast<quint8>(data.at(offset));
        if (length == 0) {
            return offset + 1;
        }
        if ((length & 0xC0) == 0xC0) {
            return offset + 2;   // 压缩指针固定 2 字节
        }
        offset += 1 + length;
    }
    return data.size();
}

quint16 readBigEndian16(const QByteArray &data, int offset)
{
    return static_cast<quint16>((static_cast<quint8>(data.at(offset)) << 8) | static_cast<quint8>(data.at(offset + 1)));
}

}  // namespace

PingResult DiagnosisProbe::ping(const QString &address, int count, int timeoutMs, bool dontFragment, int payloadBytes)
{
    PingResult result;
    if (count <= 0) {
        result.error = QStringLiteral("探测次数为 0");
        return result;
    }
    IN_ADDR target{};
    const QByteArray latin = address.toLatin1();
    if (InetPtonA(AF_INET, latin.constData(), &target) != 1) {
        result.error = QStringLiteral("地址格式无效");
        return result;
    }

    HANDLE handle = IcmpCreateFile();
    if (handle == INVALID_HANDLE_VALUE) {
        result.error = QStringLiteral("无法创建 ICMP 句柄");
        return result;
    }

    const int payload = std::clamp(payloadBytes, 1, 65000);
    std::vector<char> request(static_cast<size_t>(payload), 'p');
    std::vector<char> reply(sizeof(ICMP_ECHO_REPLY) + static_cast<size_t>(payload) + 64, 0);

    IP_OPTION_INFORMATION options{};
    options.Ttl = 64;
    options.Flags = dontFragment ? IP_FLAG_DF : 0;

    int received = 0;
    qint64 totalRtt = 0;
    int minRtt = INT_MAX;
    int maxRtt = 0;
    const int intervalMs = count > 1 ? 80 : 0;
    DWORD lastError = 0;
    ULONG lastStatus = 0;

    for (int i = 0; i < count; ++i) {
        DWORD bytes = IcmpSendEcho(handle, target.S_un.S_addr, request.data(), static_cast<WORD>(payload),
                                   &options, reply.data(), static_cast<DWORD>(reply.size()), static_cast<DWORD>(timeoutMs));
        if (bytes > 0) {
            auto *first = reinterpret_cast<ICMP_ECHO_REPLY *>(reply.data());
            lastStatus = first->Status;
            if (first->Status == IP_SUCCESS) {
                const int rtt = static_cast<int>(first->RoundTripTime);
                ++received;
                totalRtt += rtt;
                minRtt = std::min(minRtt, rtt);
                maxRtt = std::max(maxRtt, rtt);
            }
        } else {
            lastError = GetLastError();
        }
        if (intervalMs > 0 && i + 1 < count) {
            QThread::msleep(static_cast<unsigned long>(intervalMs));
        }
    }
    IcmpCloseHandle(handle);

    result.sent = count;
    result.received = received;
    result.lossPercent = 100.0 * static_cast<double>(count - received) / static_cast<double>(count);
    result.ok = received > 0;
    if (received == 0) {
        if (lastError != 0) {
            result.error = QStringLiteral("ICMP 发送失败（错误码 %1）").arg(lastError);
        } else {
            result.error = QStringLiteral("无应答（ICMP 状态码 %1）").arg(lastStatus);
        }
    }
    if (received > 0) {
        result.avgRttMs = static_cast<int>(totalRtt / received);
        result.minRttMs = minRtt == INT_MAX ? 0 : minRtt;
        result.maxRttMs = maxRtt;
    }
    return result;
}

bool DiagnosisProbe::tcpConnect(const QString &host, quint16 port, int timeoutMs, int *elapsedMs)
{
    ensureWinsock();
    QElapsedTimer timer;
    timer.start();

    const QByteArray hostUtf8 = host.toUtf8();
    const QByteArray portText = QByteArray::number(port);
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    addrinfo *addresses = nullptr;
    if (getaddrinfo(hostUtf8.constData(), portText.constData(), &hints, &addresses) != 0) {
        if (elapsedMs != nullptr) {
            *elapsedMs = static_cast<int>(timer.elapsed());
        }
        return false;
    }

    bool connected = false;
    for (addrinfo *entry = addresses; entry != nullptr && !connected; entry = entry->ai_next) {
        SOCKET socketHandle = socket(entry->ai_family, entry->ai_socktype, entry->ai_protocol);
        if (socketHandle == INVALID_SOCKET) {
            continue;
        }
        u_long nonBlocking = 1;
        ioctlsocket(socketHandle, FIONBIO, &nonBlocking);
        const int rc = connect(socketHandle, entry->ai_addr, static_cast<int>(entry->ai_addrlen));
        if (rc == 0) {
            connected = true;
        } else if (WSAGetLastError() == WSAEWOULDBLOCK) {
            fd_set writeSet;
            FD_ZERO(&writeSet);
            FD_SET(socketHandle, &writeSet);
            timeval timeout{};
            timeout.tv_sec = timeoutMs / 1000;
            timeout.tv_usec = (timeoutMs % 1000) * 1000;
            if (::select(0, nullptr, &writeSet, nullptr, &timeout) > 0) {
                int socketError = 0;
                int errorLength = sizeof(socketError);
                if (getsockopt(socketHandle, SOL_SOCKET, SO_ERROR, reinterpret_cast<char *>(&socketError), &errorLength) == 0
                    && socketError == 0) {
                    connected = true;
                }
            }
        }
        closesocket(socketHandle);
    }
    freeaddrinfo(addresses);

    if (elapsedMs != nullptr) {
        *elapsedMs = static_cast<int>(timer.elapsed());
    }
    return connected;
}

DnsResult DiagnosisProbe::resolveSystem(const QString &host)
{
    ensureWinsock();
    DnsResult result;
    result.host = host;

    QElapsedTimer timer;
    timer.start();

    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo *addresses = nullptr;
    const int rc = getaddrinfo(host.toUtf8().constData(), nullptr, &hints, &addresses);
    result.elapsedMs = static_cast<int>(timer.elapsed());
    if (rc != 0) {
        result.errorCode = rc;
        result.ok = false;
        return result;
    }

    for (addrinfo *entry = addresses; entry != nullptr; entry = entry->ai_next) {
        if (entry->ai_family != AF_INET) {
            continue;
        }
        char text[INET_ADDRSTRLEN] = {};
        auto *sin = reinterpret_cast<sockaddr_in *>(entry->ai_addr);
        if (InetNtopA(AF_INET, &sin->sin_addr, text, INET_ADDRSTRLEN) != nullptr) {
            const QString address = QString::fromLatin1(text);
            if (!address.isEmpty() && !result.addresses.contains(address)) {
                result.addresses << address;
            }
        }
    }
    freeaddrinfo(addresses);
    result.ok = !result.addresses.isEmpty();
    return result;
}

DnsResult DiagnosisProbe::resolveVia(const QString &dnsServerIp, const QString &host, int timeoutMs)
{
    ensureWinsock();
    DnsResult result;
    result.host = host;

    IN_ADDR server{};
    if (InetPtonA(AF_INET, dnsServerIp.toLatin1().constData(), &server) != 1) {
        result.errorCode = -1;
        return result;
    }

    SOCKET socketHandle = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (socketHandle == INVALID_SOCKET) {
        result.errorCode = -1;
        return result;
    }

    sockaddr_in destination{};
    destination.sin_family = AF_INET;
    destination.sin_port = htons(kDnsPort);
    destination.sin_addr = server;

    const quint16 id = static_cast<quint16>(QDateTime::currentMSecsSinceEpoch() & 0xFFFF);
    const QByteArray query = buildDnsQuery(id, host);

    QElapsedTimer timer;
    timer.start();
    if (sendto(socketHandle, query.constData(), query.size(), 0, reinterpret_cast<sockaddr *>(&destination),
               sizeof(destination)) == SOCKET_ERROR) {
        closesocket(socketHandle);
        result.errorCode = -1;
        result.elapsedMs = static_cast<int>(timer.elapsed());
        return result;
    }

    fd_set readSet;
    FD_ZERO(&readSet);
    FD_SET(socketHandle, &readSet);
    timeval timeout{};
    timeout.tv_sec = timeoutMs / 1000;
    timeout.tv_usec = (timeoutMs % 1000) * 1000;
    const int ready = ::select(0, &readSet, nullptr, nullptr, &timeout);
    if (ready <= 0) {
        closesocket(socketHandle);
        result.errorCode = -2;   // 超时
        result.elapsedMs = static_cast<int>(timer.elapsed());
        return result;
    }

    QByteArray response(4096, '\0');
    const int received = recv(socketHandle, response.data(), response.size(), 0);
    result.elapsedMs = static_cast<int>(timer.elapsed());
    closesocket(socketHandle);
    if (received < 12) {
        result.errorCode = -3;
        return result;
    }
    response.truncate(received);

    const quint16 answerCount = readBigEndian16(response, 6);
    const quint8 rcode = static_cast<quint8>(response.at(3)) & 0x0F;
    int offset = skipDnsName(response, 12);
    offset += 4;   // type + class
    for (int index = 0; index < answerCount && offset + 12 <= response.size(); ++index) {
        offset = skipDnsName(response, offset);
        if (offset + 10 > response.size()) {
            break;
        }
        const quint16 type = readBigEndian16(response, offset);
        const quint16 klass = readBigEndian16(response, offset + 2);
        const quint16 dataLength = readBigEndian16(response, offset + 8);
        offset += 10;
        if (type == 1 && klass == 1 && dataLength == 4 && offset + 4 <= response.size()) {
            IN_ADDR address{};
            memcpy(&address, response.constData() + offset, 4);
            char text[INET_ADDRSTRLEN] = {};
            if (InetNtopA(AF_INET, &address, text, INET_ADDRSTRLEN) != nullptr) {
                result.addresses << QString::fromLatin1(text);
            }
        }
        offset += dataLength;
    }
    result.ok = !result.addresses.isEmpty();
    result.errorCode = rcode;
    if (!result.ok && rcode == 0) {
        result.errorCode = -4;   // 响应里没有 A 记录
    }
    return result;
}

namespace {

// 虚拟网卡（代理 TUN / 虚拟交换机 / 回环隧道）不算"默认网关可达"的判据：
// Clash 等工具的 TUN 网卡会抢走默认路由，但它不应答 ICMP，拿它测连通性必然误报。
bool isVirtualAdapter(const IP_ADAPTER_ADDRESSES *adapter)
{
    if (adapter->IfType == IF_TYPE_TUNNEL) {
        return true;
    }
    const QString text = QString::fromWCharArray(adapter->Description) + u' '
        + QString::fromWCharArray(adapter->FriendlyName);
    const QString lower = text.toLower();
    static const char *const kMarkers[] = {
        "tun", "wintun", "tap-windows", "vpn", "clash", "mihomo", "hyper-v", "virtual", "vmware", "vethernet",
    };
    for (const char *marker : kMarkers) {
        if (lower.contains(QLatin1String(marker))) {
            return true;
        }
    }
    return false;
}

// 默认路由（0.0.0.0/0）的接口索引，取 metric 最小的一条；拿不到返回 0。
quint32 defaultRouteIfIndex()
{
    MIB_IPFORWARD_TABLE2 *table = nullptr;
    if (GetIpForwardTable2(AF_INET, &table) != NO_ERROR || table == nullptr) {
        return 0;
    }
    quint32 best = 0;
    ULONG bestMetric = ULONG_MAX;
    for (ULONG index = 0; index < table->NumEntries; ++index) {
        const MIB_IPFORWARD_ROW2 &row = table->Table[index];
        if (row.DestinationPrefix.PrefixLength != 0) {
            continue;   // 只要默认路由
        }
        if (row.NextHop.si_family != AF_INET) {
            continue;
        }
        const ULONG metric = row.Metric;   // MinGW 的 MIB_IPFORWARD_ROW2 没有 InterfaceMetric
        if (metric < bestMetric) {
            bestMetric = metric;
            best = row.InterfaceIndex;
        }
    }
    FreeMibTable(table);
    return best;
}

QString sockaddrIpv4(const SOCKET_ADDRESS &address)
{
    if (address.lpSockaddr == nullptr || address.lpSockaddr->sa_family != AF_INET) {
        return {};
    }
    char text[INET_ADDRSTRLEN] = {};
    const auto *sin = reinterpret_cast<const sockaddr_in *>(address.lpSockaddr);
    if (InetNtopA(AF_INET, &sin->sin_addr, text, INET_ADDRSTRLEN) == nullptr) {
        return {};
    }
    return QString::fromLatin1(text);
}

} // namespace

AdapterFacts DiagnosisProbe::adapterFacts()
{
    AdapterFacts facts;
    ULONG size = 15000;
    std::vector<char> buffer(size);
    auto *addresses = reinterpret_cast<IP_ADAPTER_ADDRESSES *>(buffer.data());
    ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_INCLUDE_GATEWAYS;

    for (int attempt = 0; attempt < 3; ++attempt) {
        const ULONG rc = GetAdaptersAddresses(AF_INET, flags, nullptr, addresses, &size);
        if (rc == ERROR_SUCCESS) {
            break;
        }
        if (rc != ERROR_BUFFER_OVERFLOW) {
            return facts;
        }
        buffer.resize(size);
        addresses = reinterpret_cast<IP_ADAPTER_ADDRESSES *>(buffer.data());
    }

    // 先在"物理、带默认网关"的网卡里挑一块，避免被代理 TUN 网卡带偏；
    // 打分：物理 +5，有网关 +2，是默认路由 +1。全都不满足时退化为任意已连接网卡。
    const quint32 defaultIndex = defaultRouteIfIndex();
    IP_ADAPTER_ADDRESSES *pick = nullptr;
    int pickScore = -1;
    bool pickVirtual = false;
    for (auto *adapter = addresses; adapter != nullptr; adapter = adapter->Next) {
        if (adapter->OperStatus != IfOperStatusUp || adapter->IfType == IF_TYPE_SOFTWARE_LOOPBACK) {
            continue;
        }
        facts.anyUp = true;
        const bool virt = isVirtualAdapter(adapter);
        const bool hasGateway = adapter->FirstGatewayAddress != nullptr;
        const bool isDefault = defaultIndex != 0 && adapter->IfIndex == defaultIndex;
        const int score = (virt ? 0 : 5) + (hasGateway ? 2 : 0) + (isDefault ? 1 : 0);
        if (score > pickScore) {
            pickScore = score;
            pick = adapter;
            pickVirtual = virt;
        }
    }
    if (pick == nullptr) {
        return facts;
    }

    facts.name = QString::fromWCharArray(pick->FriendlyName);
    for (auto *unicast = pick->FirstUnicastAddress; unicast != nullptr; unicast = unicast->Next) {
        const QString text = sockaddrIpv4(unicast->Address);
        if (!text.isEmpty()) {
            facts.ipv4 = text;
            break;
        }
    }
    // 虚拟网卡上的"网关"（如 TUN 的 26.0.0.1）不通是正常的，不作为网关判据。
    if (!pickVirtual) {
        for (auto *gateway = pick->FirstGatewayAddress; gateway != nullptr; gateway = gateway->Next) {
            const QString text = sockaddrIpv4(gateway->Address);
            if (!text.isEmpty()) {
                facts.gateway = text;
                break;
            }
        }
    }
    for (auto *dns = pick->FirstDnsServerAddress; dns != nullptr; dns = dns->Next) {
        const QString server = sockaddrIpv4(dns->Address);
        if (!server.isEmpty() && !facts.dnsServers.contains(server)) {
            facts.dnsServers << server;
        }
    }
    return facts;
}

TrafficSample DiagnosisProbe::interfaceTraffic()
{
    TrafficSample sample;
    PMIB_IF_TABLE2 table = nullptr;
    if (GetIfTable2(&table) != NO_ERROR || table == nullptr) {
        return sample;
    }
    for (ULONG index = 0; index < table->NumEntries; ++index) {
        const MIB_IF_ROW2 &row = table->Table[index];
        if (row.OperStatus != IfOperStatusUp || row.Type == IF_TYPE_SOFTWARE_LOOPBACK) {
            continue;
        }
        sample.rxBytes += row.InOctets;
        sample.txBytes += row.OutOctets;
    }
    FreeMibTable(table);
    sample.ok = true;
    return sample;
}

QVector<ServiceState> DiagnosisProbe::queryServices(const QStringList &serviceNames)
{
    QVector<ServiceState> states;
    SC_HANDLE manager = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (manager == nullptr) {
        return states;
    }
    for (const QString &name : serviceNames) {
        ServiceState state;
        state.name = name;
        SC_HANDLE service = OpenServiceW(manager, reinterpret_cast<LPCWSTR>(name.utf16()), SERVICE_QUERY_STATUS);
        if (service != nullptr) {
            SERVICE_STATUS_PROCESS status{};
            DWORD needed = 0;
            if (QueryServiceStatusEx(service, SC_STATUS_PROCESS_INFO, reinterpret_cast<LPBYTE>(&status), sizeof(status), &needed)) {
                state.running = status.dwCurrentState == SERVICE_RUNNING;
            }
            CloseServiceHandle(service);
        }
        states.append(state);
    }
    CloseServiceHandle(manager);
    return states;
}

QStringList DiagnosisProbe::suspiciousHostsEntries()
{
    QStringList suspicious;
    const QStringList candidates = {
        QStringLiteral("C:/Windows/System32/drivers/etc/hosts"),
        QStringLiteral("C:/Windows/System32/drivers/etc/hosts.ics"),
    };
    QFile file(candidates.first());
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return suspicious;
    }
    const QString content = QString::fromUtf8(file.readAll());
    file.close();

    const QStringList lines = content.split(QLatin1Char('\n'));
    for (const QString &rawLine : lines) {
        QString line = rawLine;
        const int comment = line.indexOf(QLatin1Char('#'));
        if (comment >= 0) {
            line = line.left(comment);
        }
        line = line.trimmed();
        if (line.isEmpty()) {
            continue;
        }
        const QStringList parts = line.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        if (parts.size() < 2) {
            continue;
        }
        const QString address = parts.first();
        if (address == QStringLiteral("127.0.0.1") || address == QStringLiteral("::1")
            || address.compare(QStringLiteral("localhost"), Qt::CaseInsensitive) == 0) {
            continue;
        }
        const bool looksLoopback = address.startsWith(QStringLiteral("127."));
        if (looksLoopback) {
            continue;
        }
        suspicious << line;
    }
    return suspicious;
}

int DiagnosisProbe::establishedConnectionCount()
{
    DWORD size = 0;
    if (GetExtendedTcpTable(nullptr, &size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0) != ERROR_INSUFFICIENT_BUFFER) {
        return 0;
    }
    std::vector<char> buffer(size);
    if (GetExtendedTcpTable(buffer.data(), &size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0) != NO_ERROR) {
        return 0;
    }
    auto *table = reinterpret_cast<PMIB_TCPTABLE_OWNER_PID>(buffer.data());
    int count = 0;
    for (DWORD index = 0; index < table->dwNumEntries; ++index) {
        if (table->table[index].dwState == MIB_TCP_STATE_ESTAB) {
            ++count;
        }
    }
    return count;
}

int DiagnosisProbe::sameChannelApCount(const QString &ssid, quint32 channel)
{
    if (ssid.isEmpty() || channel == 0) {
        return -1;
    }
    HANDLE client = nullptr;
    DWORD version = 0;
    if (WlanOpenHandle(2, nullptr, &version, &client) != ERROR_SUCCESS) {
        return -1;
    }

    PWLAN_INTERFACE_INFO_LIST interfaces = nullptr;
    if (WlanEnumInterfaces(client, nullptr, &interfaces) != ERROR_SUCCESS || interfaces == nullptr) {
        WlanCloseHandle(client, nullptr);
        return -1;
    }

    const QByteArray ssidBytes = ssid.toUtf8();
    int matches = -1;
    for (DWORD index = 0; index < interfaces->dwNumberOfItems; ++index) {
        PWLAN_BSS_LIST list = nullptr;
        const WLAN_INTERFACE_INFO &info = interfaces->InterfaceInfo[index];
        if (WlanGetNetworkBssList(client, &info.InterfaceGuid, nullptr, dot11_BSS_type_any, FALSE, nullptr, &list) != ERROR_SUCCESS
            || list == nullptr) {
            continue;
        }
        if (matches < 0) {
            matches = 0;
        }
        for (DWORD entry = 0; entry < list->dwNumberOfItems; ++entry) {
            const WLAN_BSS_ENTRY &bss = list->wlanBssEntries[entry];
            const int ssidLength = static_cast<int>(bss.dot11Ssid.uSSIDLength);
            if (ssidLength != ssidBytes.size() || ssidLength <= 0) {
                continue;
            }
            if (memcmp(bss.dot11Ssid.ucSSID, ssidBytes.constData(), static_cast<size_t>(ssidLength)) != 0) {
                continue;
            }
            const quint32 kilohertz = bss.ulChCenterFrequency;
            quint32 bssChannel = 0;
            if (kilohertz >= 2412000 && kilohertz <= 2484000) {
                bssChannel = (kilohertz - 2407000) / 5000;
            } else if (kilohertz >= 5000000) {
                bssChannel = (kilohertz - 5000000) / 5000;
            }
            if (bssChannel == channel) {
                ++matches;
            }
        }
        WlanFreeMemory(list);
    }
    WlanFreeMemory(interfaces);
    WlanCloseHandle(client, nullptr);
    return matches;
}

}  // namespace pulse::platform
