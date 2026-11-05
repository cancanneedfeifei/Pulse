#include "core/store/SnapshotStore.h"

#include <algorithm>

namespace pulse::core {

SnapshotStore::SnapshotStore(int capacity, QObject *parent)
    : QObject(parent)
    , m_capacity(std::max(1, capacity))
{
}

void SnapshotStore::append(const SystemSnapshot &snapshot)
{
    m_history.push_back(snapshot);
    while (static_cast<int>(m_history.size()) > m_capacity) {
        m_history.pop_front();
    }
    emit snapshotAppended(snapshot);
}

std::optional<SystemSnapshot> SnapshotStore::latest() const
{
    if (m_history.empty()) {
        return std::nullopt;
    }
    return m_history.back();
}

std::vector<std::optional<double>> SnapshotStore::cpuUsageSeries() const
{
    std::vector<std::optional<double>> series;
    series.reserve(m_history.size());
    for (const auto &snapshot : m_history) {
        series.push_back(snapshot.cpu.usagePercent.value);
    }
    return series;
}

std::vector<std::optional<double>> SnapshotStore::memoryUsageSeries() const
{
    std::vector<std::optional<double>> series;
    series.reserve(m_history.size());
    for (const auto &snapshot : m_history) {
        series.push_back(snapshot.memory.usagePercent.value);
    }
    return series;
}

} // namespace pulse::core