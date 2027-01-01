#include "core/alerts/AlertEngine.h"

#include <algorithm>
#include <cmath>

#include "core/format/UnitFormat.h"
#include "core/model/SystemSnapshot.h"

namespace pulse::core {
namespace {

constexpr qint64 kConnectivityFreshMs = 60 * 1000;   ///< 连接状态超过这个年纪就不拿来告警
constexpr qint64 kCpuWindowSlackMs = 5 * 1000;
constexpr std::size_t kCpuMinSamples = 15;

/// 卷标识：盘符（"C:"）；没有盘符时退回挂载点。
QString volumeKey(const VolumeInfo &volume)
{
    const QString trimmed = volume.mountPoint.left(2);
    return trimmed.isEmpty() ? volume.mountPoint : trimmed;
}

QString formatGb(quint64 bytes)
{
    return QString::number(static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0), 'f', 1);
}

} // namespace

void AlertEngine::configure(const Config &config)
{
    m_config = config;
    m_temperature.configure(config.temperatureEnabled, config.temperatureThresholdC,
                            config.temperatureCooldownSeconds);
}

void AlertEngine::resetCooldowns()
{
    m_temperature.resetCooldown();
    m_networkLastFiredMs = -1;
    m_networkWasBad = false;
    m_networkInitialised = false;
    m_wifiBandWasBad = false;
    m_wifiBandInitialised = false;
    m_wifiBandLastFiredMs = -1;
    m_diskLastFiredMs.clear();
    m_cpuSamples.clear();
    m_cpuLastFiredMs = -1;
}

std::vector<AlertEngine::Event> AlertEngine::check(const SystemSnapshot &snapshot, qint64 nowMs)
{
    std::vector<Event> events;
    if (const auto event = checkTemperature(snapshot, nowMs)) {
        events.push_back(*event);
    }
    if (const auto event = checkNetwork(snapshot, nowMs)) {
        events.push_back(*event);
    }
    if (const auto event = checkWifiBand(snapshot, nowMs)) {
        events.push_back(*event);
    }
    if (const auto event = checkDisks(snapshot, nowMs)) {
        events.push_back(*event);
    }
    if (const auto event = checkCpuSustained(snapshot, nowMs)) {
        events.push_back(*event);
    }
    return events;
}

std::optional<AlertEngine::Event> AlertEngine::checkTemperature(const SystemSnapshot &snapshot,
                                                                qint64 nowMs)
{
    const auto alert = m_temperature.check(snapshot, nowMs);
    if (!alert) {
        return std::nullopt;
    }
    return Event{alert->title, alert->body};
}

std::optional<AlertEngine::Event> AlertEngine::checkNetwork(const SystemSnapshot &snapshot,
                                                            qint64 nowMs)
{
    if (!m_config.networkEnabled) {
        return std::nullopt;
    }

    const ConnectivityInfo &info = snapshot.connectivity;
    // 探测结果太旧或还没探测过：不用它下结论，否则启动瞬间会误报
    if (info.checkedAtMs <= 0 || nowMs - info.checkedAtMs > kConnectivityFreshMs) {
        return std::nullopt;
    }

    QString problem;
    if (!info.hasDefaultRoute) {
        problem = QStringLiteral("系统没有默认网关，网络可能已断开。");
    } else if (info.proxyMode == ProxyMode::Manual && !info.proxyReachable) {
        problem = QStringLiteral("系统代理 %1 已开启但端口不可达，网页与测速都会失败（WinHTTP 12029）。")
                      .arg(info.proxyServer);
    }

    const bool bad = !problem.isEmpty();
    const bool wasBad = m_networkWasBad;
    const bool initialised = m_networkInitialised;
    m_networkWasBad = bad;
    m_networkInitialised = true;

    if (!bad || (initialised && wasBad)) {   // 正常，或异常还在持续：不重复弹
        return std::nullopt;
    }
    if (m_networkLastFiredMs >= 0
        && nowMs - m_networkLastFiredMs
               < static_cast<qint64>(m_config.networkCooldownSeconds) * 1000) {
        return std::nullopt;
    }

    m_networkLastFiredMs = nowMs;
    return Event{QStringLiteral("网络连接异常"), problem};
}

std::optional<AlertEngine::Event> AlertEngine::checkWifiBand(const SystemSnapshot &snapshot,
                                                             qint64 nowMs)
{
    if (!m_config.wifiBandEnabled) {
        return std::nullopt;
    }

    // 快照里只有已连接的无线网卡才会带 band；这里只看 2.4 GHz
    const NetworkInfo *wifi = nullptr;
    for (const auto &nic : snapshot.network) {
        if (nic.isWireless && nic.band == WifiBand::Band2_4GHz) {
            wifi = &nic;
            break;
        }
    }

    const bool bad = wifi != nullptr;
    const bool wasBad = m_wifiBandWasBad;
    const bool initialised = m_wifiBandInitialised;
    m_wifiBandWasBad = bad;
    m_wifiBandInitialised = true;

    if (!bad || (initialised && wasBad)) {
        return std::nullopt;
    }
    if (m_wifiBandLastFiredMs >= 0
        && nowMs - m_wifiBandLastFiredMs
               < static_cast<qint64>(m_config.wifiBandCooldownSeconds) * 1000) {
        return std::nullopt;
    }

    m_wifiBandLastFiredMs = nowMs;
    const QString channel =
        wifi->channel > 0 ? QStringLiteral("（信道 %1）").arg(wifi->channel) : QString();
    const QString networkName = wifi->ssid.isEmpty()
                                    ? QStringLiteral("当前 Wi-Fi")
                                    : QStringLiteral("当前 Wi-Fi「%1」").arg(wifi->ssid);
    return Event{QStringLiteral("Wi-Fi 频段异常"),
                 QStringLiteral("%1在 2.4 GHz%2，易受干扰和掉速；建议切到 5 GHz，"
                                "可在「网络」页一键切换。")
                     .arg(networkName, channel)};
}

std::optional<AlertEngine::Event> AlertEngine::checkDisks(const SystemSnapshot &snapshot,
                                                          qint64 nowMs)
{
    if (!m_config.diskEnabled) {
        return std::nullopt;
    }

    const double threshold = std::max(0.5, m_config.diskFreePercent);
    const qint64 cooldownMs = static_cast<qint64>(m_config.diskCooldownSeconds) * 1000;

    for (const auto &volume : snapshot.volumes) {
        if (volume.totalBytes == 0) {
            continue;
        }
        const double freePercent =
            static_cast<double>(volume.freeBytes) * 100.0 / static_cast<double>(volume.totalBytes);
        if (freePercent >= threshold) {
            continue;
        }

        const QString key = volumeKey(volume);
        const qint64 last = m_diskLastFiredMs.value(key, -1);
        if (last >= 0 && nowMs - last < cooldownMs) {
            continue;
        }

        m_diskLastFiredMs.insert(key, nowMs);
        return Event{QStringLiteral("磁盘空间不足"),
                     QStringLiteral("%1 剩余 %2 GB（%3%），低于 %4% 阈值。")
                         .arg(key, formatGb(volume.freeBytes),
                              QString::number(freePercent, 'f', 0),
                              QString::number(threshold, 'f', 0))};
    }
    return std::nullopt;
}

std::optional<AlertEngine::Event> AlertEngine::checkCpuSustained(const SystemSnapshot &snapshot,
                                                                 qint64 nowMs)
{
    const auto usage = snapshot.cpu.usagePercent.value;
    if (!usage.has_value()) {
        m_cpuSamples.clear();
        return std::nullopt;
    }

    m_cpuSamples.emplace_back(nowMs, *usage);
    while (!m_cpuSamples.empty() && nowMs - m_cpuSamples.front().first > m_config.cpuSustainedMs
               + kCpuWindowSlackMs) {
        m_cpuSamples.pop_front();
    }

    if (!m_config.cpuSustainedEnabled) {
        return std::nullopt;
    }
    if (m_cpuSamples.size() < kCpuMinSamples) {
        return std::nullopt;
    }

    const qint64 span = m_cpuSamples.back().first - m_cpuSamples.front().first;
    if (span < m_config.cpuSustainedMs) {
        return std::nullopt;
    }

    const bool allHigh = std::all_of(m_cpuSamples.begin(), m_cpuSamples.end(),
                                     [this](const std::pair<qint64, double> &sample) {
                                         return sample.second >= m_config.cpuSustainedPercent;
                                     });
    if (!allHigh) {
        return std::nullopt;
    }
    if (m_cpuLastFiredMs >= 0
        && nowMs - m_cpuLastFiredMs < static_cast<qint64>(m_config.cpuCooldownSeconds) * 1000) {
        return std::nullopt;
    }

    m_cpuLastFiredMs = nowMs;
    return Event{QStringLiteral("CPU 持续高负载"),
                 QStringLiteral("CPU 已连续 %1 秒高于 %2%（当前 %3%）。")
                     .arg(QString::number(m_config.cpuSustainedMs / 1000),
                          QString::number(m_config.cpuSustainedPercent, 'f', 0),
                          QString::number(*usage, 'f', 0))};
}

} // namespace pulse::core
