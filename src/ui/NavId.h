#pragma once

#include <QMetaType>
#include <QString>

namespace pulse::ui {

/// 导航项。顺序固定（AGENTS.md §8.1），不得增删或重排。
enum class NavId {
    Overview,
    Cpu,
    Gpu,
    Memory,
    Storage,
    Network,
    Power,
    Settings,
    Count,
};

inline constexpr int kNavCount = static_cast<int>(NavId::Count);

inline QString navLabel(NavId id)
{
    switch (id) {
    case NavId::Overview: return QStringLiteral("总览");
    case NavId::Cpu:      return QStringLiteral("CPU");
    case NavId::Gpu:      return QStringLiteral("GPU");
    case NavId::Memory:   return QStringLiteral("内存");
    case NavId::Storage:  return QStringLiteral("存储");
    case NavId::Network:  return QStringLiteral("网络");
    case NavId::Power:    return QStringLiteral("电源");
    case NavId::Settings: return QStringLiteral("设置");
    case NavId::Count:    break;
    }
    return {};
}

inline QString navPageObjectName(NavId id)
{
    switch (id) {
    case NavId::Overview: return QStringLiteral("overviewPage");
    case NavId::Cpu:      return QStringLiteral("cpuPage");
    case NavId::Gpu:      return QStringLiteral("gpuPage");
    case NavId::Memory:   return QStringLiteral("memoryPage");
    case NavId::Storage:  return QStringLiteral("storagePage");
    case NavId::Network:  return QStringLiteral("networkPage");
    case NavId::Power:    return QStringLiteral("powerPage");
    case NavId::Settings: return QStringLiteral("settingsPage");
    case NavId::Count:    break;
    }
    return {};
}

} // namespace pulse::ui

Q_DECLARE_METATYPE(pulse::ui::NavId)
