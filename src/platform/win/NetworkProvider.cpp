#include "platform/win/NetworkProvider.h"

#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>

#include <set>
#include <vector>

#include <QDateTime>

#include "platform/win/NetworkAccumulator.h"
#include "platform/win/PdhQuery.h"
#include "platform/win/WifiLink.h"

namespace pulse::platform {
namespace {

// IF_TYPE 见 ifdef.h：6 = Ethernet CSMA/CD，71 = IEEE 802.11
constexpr ULONG kTypeEthernet = 6;
constexpr ULONG kTypeWifi = 71;

bool isPhysicalType(ULONG type)
{
    return type == kTypeEthernet || type == kTypeWifi;
}

QString typeName(ULONG type)
{
    return type == kTypeWifi ? QStringLiteral("Wi-Fi") : QStringLiteral("Ethernet");
}

struct AdapterEntry {
    quint32 key = 0;              // ifIndex，用作累计的稳定键
    QString description;
    QString type;
    quint64 linkSpeedBps = 0;
    PDH_HCOUNTER rxCounter = nullptr;
    PDH_HCOUNTER txCounter = nullptr;
};

} // namespace

struct NetworkProvider::Impl {
    detail::PdhQuery pdh;
    std::vector<AdapterEntry> adapters;
    NetworkAccumulator accumulator;
    bool primed = false;

    // Wi-Fi 查询（WlanOpenHandle + EnumInterfaces + BSS 列表）单次 10~30 ms，
    // 比 PDH 重一个量级：降频到 5 秒一次，其余采样复用缓存。
    static constexpr qint64 kWifiCacheMs = 5000;
    WifiLinkInfo wifi;
    bool wifiQueried = false;
    qint64 wifiQueriedAtMs = 0;
};

NetworkProvider::NetworkProvider()
    : m_impl(std::make_unique<Impl>())
{
}

NetworkProvider::~NetworkProvider() = default;

QString NetworkProvider::name() const
{
    return QStringLiteral("iphlpapi+pdh");
}

bool NetworkProvider::initialize(QString *error)
{
    ULONG bufferSize = 16 * 1024;
    std::vector<unsigned char> buffer(bufferSize);
    ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;

    ULONG status = ::GetAdaptersAddresses(AF_UNSPEC, flags, nullptr,
                                          reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buffer.data()),
                                          &bufferSize);
    if (status == ERROR_BUFFER_OVERFLOW) {
        buffer.resize(bufferSize);
        status = ::GetAdaptersAddresses(AF_UNSPEC, flags, nullptr,
                                        reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buffer.data()),
                                        &bufferSize);
    }
    if (status != NO_ERROR) {
        if (error != nullptr) {
            *error = QStringLiteral("GetAdaptersAddresses 失败 (%1)").arg(status);
        }
        return false;
    }

    if (!m_impl->pdh.open(error)) {
        return false;
    }

    // 只有具备 PDH 计数器的适配器才纳入：虚拟网卡（VMware / VPN）没有对应实例
    QMap<QString, QString> pdhInstances;   // lower(description) -> 原始实例名
    const QStringList instances = detail::enumeratePdhInstances(QStringLiteral("Network Interface"));
    for (const QString &instance : instances) {
        pdhInstances.insert(instance.toLower(), instance);
    }

    for (auto *address = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buffer.data());
         address != nullptr; address = address->Next) {
        if (!isPhysicalType(address->IfType)) {
            continue;
        }
        if (address->OperStatus != IfOperStatusUp) {
            continue;
        }
        if (address->Description == nullptr) {
            continue;
        }

        const QString description = QString::fromWCharArray(address->Description);
        const auto pdhIt = pdhInstances.constFind(description.toLower());
        if (pdhIt == pdhInstances.constEnd()) {
            continue;   // 没有计数器 → 视为虚拟/非物理
        }

        AdapterEntry entry;
        entry.key = address->IfIndex;
        entry.description = description;
        entry.type = typeName(address->IfType);
        entry.linkSpeedBps = address->TransmitLinkSpeed;

        const QString instance = pdhIt.value();
        m_impl->pdh.addCounter(
            QStringLiteral("\\Network Interface(%1)\\Bytes Received/sec").arg(instance),
            &entry.rxCounter, nullptr);
        m_impl->pdh.addCounter(
            QStringLiteral("\\Network Interface(%1)\\Bytes Sent/sec").arg(instance),
            &entry.txCounter, nullptr);

        m_impl->adapters.push_back(entry);
    }

    return true;
}

void NetworkProvider::sample(std::vector<core::NetworkInfo> &out)
{
    out.clear();
    if (m_impl->adapters.empty()) {
        return;
    }

    QString collectError;
    bool collected = m_impl->pdh.collect(&collectError);
    if (collected && !m_impl->primed) {
        m_impl->primed = true;
        collected = false;
    }

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    std::set<quint32> alive;

    // Wi-Fi 状态降频查询（5 秒缓存）
    if (!m_impl->wifiQueried || now - m_impl->wifiQueriedAtMs >= Impl::kWifiCacheMs) {
        QString wifiError;
        const auto wifi = WifiLink::query(&wifiError);
        m_impl->wifi = wifi.value_or(WifiLinkInfo{});
        m_impl->wifiQueried = true;
        m_impl->wifiQueriedAtMs = now;
    }

    for (const auto &adapter : m_impl->adapters) {
        double rxRate = 0.0;
        double txRate = 0.0;
        const bool rxOk = collected && adapter.rxCounter != nullptr
                          && m_impl->pdh.doubleValue(adapter.rxCounter, &rxRate, nullptr);
        const bool txOk = collected && adapter.txCounter != nullptr
                          && m_impl->pdh.doubleValue(adapter.txCounter, &txRate, nullptr);

        alive.insert(adapter.key);
        m_impl->accumulator.update(adapter.key, rxOk ? rxRate : 0.0, txOk ? txRate : 0.0, now);

        core::NetworkInfo info;
        info.name = adapter.description;
        info.type = adapter.type;
        info.isUp = true;
        info.linkSpeedBps = adapter.linkSpeedBps;

        info.rxBytesPerSec = rxOk
                                 ? core::Metric<double>::available(rxRate)
                                 : core::Metric<double>::unavailable(QStringLiteral("PDH 首帧或无计数器"));
        info.txBytesPerSec = txOk
                                 ? core::Metric<double>::available(txRate)
                                 : core::Metric<double>::unavailable(QStringLiteral("PDH 首帧或无计数器"));

        auto rxTotal = core::Metric<quint64>::available(m_impl->accumulator.sessionRx(adapter.key));
        rxTotal.detail = QStringLiteral("本次会话累计（Pulse 积分）");
        info.totalRxBytes = rxTotal;

        auto txTotal = core::Metric<quint64>::available(m_impl->accumulator.sessionTx(adapter.key));
        txTotal.detail = QStringLiteral("本次会话累计（Pulse 积分）");
        info.totalTxBytes = txTotal;

        // 无线网卡：填 Wi-Fi 链路信息（频段/信道/协议/协商速率/信号）
        if (adapter.type == QStringLiteral("Wi-Fi")) {
            info.isWireless = true;
            if (m_impl->wifi.connected) {
                info.ssid = m_impl->wifi.ssid;
                info.radioType = m_impl->wifi.radioType;
                info.channel = m_impl->wifi.channel;
                info.band = m_impl->wifi.band;
                info.phyRxRateKbps = m_impl->wifi.rxRateKbps;
                info.phyTxRateKbps = m_impl->wifi.txRateKbps;
                info.signalQuality = m_impl->wifi.signalQuality;
                info.bandPreferred = core::isPreferredWifiBand(m_impl->wifi.band);
            }
        }

        out.push_back(std::move(info));
    }

    m_impl->accumulator.retainOnly(alive);
}

} // namespace pulse::platform