#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace pulse::platform {

/// ICMP 探测结果。count 为 0 时表示无法发起（例如地址非法）。
struct PingResult {
    bool ok = false;
    int sent = 0;
    int received = 0;
    double lossPercent = 0.0;
    int minRttMs = 0;
    int avgRttMs = 0;
    int maxRttMs = 0;
    QString error;
};

struct DnsResult {
    QString host;
    bool ok = false;
    int elapsedMs = 0;
    QStringList addresses;
    int errorCode = 0;
};

struct TrafficSample {
    quint64 rxBytes = 0;
    quint64 txBytes = 0;
    bool ok = false;
};

/// 单个网络服务状态（只读查询，不启停）。
struct ServiceState {
    QString name;
    bool running = false;
};

/// 当前活动网卡的 IPv4 配置（只取第一条已启用、有网关的适配器）。
struct AdapterFacts {
    bool anyUp = false;
    QString name;
    QString ipv4;
    QString gateway;
    QStringList dnsServers;
};

/// 手动网络诊断的原生探测集合。全部为阻塞调用，**只能在工作线程中使用**。
class DiagnosisProbe {
public:
    /// IPv4 ICMP 探测。dontFragment 用于 MTU 测试；payloadBytes 默认 32。
    static PingResult ping(const QString &address, int count, int timeoutMs,
                           bool dontFragment = false, int payloadBytes = 32);

    /// 非阻塞 connect + select 实现，超时可控。
    static bool tcpConnect(const QString &host, quint16 port, int timeoutMs, int *elapsedMs = nullptr);

    /// 系统 DNS 解析（getaddrinfo），返回全部 IPv4 地址。
    static DnsResult resolveSystem(const QString &host);

    /// 直接向指定 DNS 服务器（UDP 53）发 A 查询，用于与系统解析结果对比。
    static DnsResult resolveVia(const QString &dnsServerIp, const QString &host, int timeoutMs);

    /// 读取当前活动网卡的 IPv4 / 网关 / DNS 配置。
    static AdapterFacts adapterFacts();

    /// 全部已启用接口的累计字节数（用于差分算总吞吐）。
    static TrafficSample interfaceTraffic();

    /// 查询服务是否运行；服务不存在时 running=false 且 name 保留。
    static QVector<ServiceState> queryServices(const QStringList &serviceNames);

    /// hosts 文件中指向本机以外的可疑映射（返回原行文本）。
    static QStringList suspiciousHostsEntries();

    /// 当前 ESTABLISHED 状态的 TCP 连接数。
    static int establishedConnectionCount();

    /// 扫描周边 BSS，统计与给定 SSID + 信道相同的 AP 数量。无法扫描时返回 -1。
    static int sameChannelApCount(const QString &ssid, quint32 channel);
};

}  // namespace pulse::platform
