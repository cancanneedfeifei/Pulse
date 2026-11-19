#pragma once

#include <QString>
#include <optional>

namespace pulse::core {

struct SystemSnapshot;

/// 温度告警：CPU / 任一 GPU 温度超过阈值时触发一次（带冷却时间）。
class TemperatureAlert
{
public:
    struct Event {
        QString title;
        QString body;
        double temperatureC = 0.0;
        double thresholdC = 0.0;
    };

    void configure(bool enabled, double thresholdC, int cooldownSeconds);

    /// 返回需要弹出的告警；冷却期内或未超阈值时返回 nullopt。
    std::optional<Event> check(const SystemSnapshot &snapshot, qint64 nowMs);

    void resetCooldown();

private:
    bool m_enabled = true;
    double m_thresholdC = 85.0;
    qint64 m_cooldownMs = 60000;
    qint64 m_lastFiredMs = -1;
};

} // namespace pulse::core
