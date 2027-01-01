#pragma once

#include <deque>
#include <optional>
#include <utility>
#include <vector>

#include <QHash>
#include <QString>

#include "core/alerts/TemperatureAlert.h"

namespace pulse::core {

struct SystemSnapshot;

/// 多规则告警：温度（沿用 TemperatureAlert）+ 网络不可用 + Wi-Fi 频段异常
/// + 磁盘空间不足 + CPU 持续高负载。
/// 每条规则各自冷却，只在"进入异常"时触发一次，避免托盘气泡轰炸。
class AlertEngine
{
public:
    struct Config {
        bool temperatureEnabled = true;
        double temperatureThresholdC = 85.0;
        int temperatureCooldownSeconds = 60;   ///< 沿用设置页的冷却时间

        bool networkEnabled = true;
        int networkCooldownSeconds = 300;

        bool wifiBandEnabled = true;
        int wifiBandCooldownSeconds = 300;

        bool diskEnabled = true;
        double diskFreePercent = 10.0;
        int diskCooldownSeconds = 600;

        bool cpuSustainedEnabled = true;
        double cpuSustainedPercent = 90.0;
        qint64 cpuSustainedMs = 30000;
        int cpuCooldownSeconds = 300;
    };

    struct Event {
        QString title;
        QString body;
    };

    void configure(const Config &config);

    /// 返回本次需要弹出的告警（可能 0~N 条）。nowMs 与 snapshot.timestampMs 同一时间基准。
    std::vector<Event> check(const SystemSnapshot &snapshot, qint64 nowMs);

    void resetCooldowns();

private:
    std::optional<Event> checkTemperature(const SystemSnapshot &snapshot, qint64 nowMs);
    std::optional<Event> checkNetwork(const SystemSnapshot &snapshot, qint64 nowMs);
    std::optional<Event> checkWifiBand(const SystemSnapshot &snapshot, qint64 nowMs);
    std::optional<Event> checkDisks(const SystemSnapshot &snapshot, qint64 nowMs);
    std::optional<Event> checkCpuSustained(const SystemSnapshot &snapshot, qint64 nowMs);

    Config m_config;
    TemperatureAlert m_temperature;

    // 网络：只在 正常→异常 的边沿触发
    bool m_networkWasBad = false;
    bool m_networkInitialised = false;
    qint64 m_networkLastFiredMs = -1;

    // Wi-Fi 频段：只在 不是 2.4 GHz → 2.4 GHz 的边沿触发
    bool m_wifiBandWasBad = false;
    bool m_wifiBandInitialised = false;
    qint64 m_wifiBandLastFiredMs = -1;

    // 磁盘：按卷标识分别冷却
    QHash<QString, qint64> m_diskLastFiredMs;

    // CPU 持续高负载：只保留最近一个窗口的样本
    std::deque<std::pair<qint64, double>> m_cpuSamples;
    qint64 m_cpuLastFiredMs = -1;
};

} // namespace pulse::core
