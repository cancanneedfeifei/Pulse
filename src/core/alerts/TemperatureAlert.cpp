#include "core/alerts/TemperatureAlert.h"

#include <algorithm>
#include <vector>

#include "core/model/SystemSnapshot.h"

namespace pulse::core {

void TemperatureAlert::configure(bool enabled, double thresholdC, int cooldownSeconds)
{
    m_enabled = enabled;
    m_thresholdC = thresholdC;
    m_cooldownMs = static_cast<qint64>(std::max(10, cooldownSeconds)) * 1000;
}

void TemperatureAlert::resetCooldown()
{
    m_lastFiredMs = -1;
}

std::optional<TemperatureAlert::Event> TemperatureAlert::check(const SystemSnapshot &snapshot,
                                                               qint64 nowMs)
{
    if (!m_enabled) {
        return std::nullopt;
    }

    struct Candidate {
        QString name;
        double value;
    };
    std::vector<Candidate> candidates;

    if (snapshot.cpu.temperatureC.value.has_value()) {
        candidates.push_back({QStringLiteral("CPU"), *snapshot.cpu.temperatureC.value});
    }
    for (const auto &gpu : snapshot.gpus) {
        if (gpu.temperatureC.value.has_value()) {
            candidates.push_back({gpu.name.isEmpty() ? QStringLiteral("GPU") : gpu.name,
                                  *gpu.temperatureC.value});
        }
    }

    if (candidates.empty()) {
        return std::nullopt;
    }

    const auto hottest = std::max_element(candidates.begin(), candidates.end(),
                                          [](const Candidate &a, const Candidate &b) {
                                              return a.value < b.value;
                                          });
    if (hottest->value <= m_thresholdC) {
        return std::nullopt;
    }
    if (m_lastFiredMs >= 0 && nowMs - m_lastFiredMs < m_cooldownMs) {
        return std::nullopt;
    }

    m_lastFiredMs = nowMs;

    Event event;
    event.temperatureC = hottest->value;
    event.thresholdC = m_thresholdC;
    event.title = QStringLiteral("%1 温度过高").arg(hottest->name);
    event.body = QStringLiteral("当前 %1 °C，已超过阈值 %2 °C")
                     .arg(QString::number(hottest->value, 'f', 0),
                          QString::number(m_thresholdC, 'f', 0));
    return event;
}

} // namespace pulse::core
