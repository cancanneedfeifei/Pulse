#pragma once

#include <optional>

#include <QtGlobal>

#include "core/model/SystemSnapshot.h"

namespace pulse::platform {

// BATTERY_STATUS.PowerState 位标志（batclass.h）
constexpr quint32 kPowerOnLine = 0x00000001;      // AC 电源可用
constexpr quint32 kPowerDischarging = 0x00000002; // 正在放电
constexpr quint32 kPowerCharging = 0x00000004;    // 正在充电
constexpr quint32 kPowerCritical = 0x00000008;    // 临界

// BATTERY_STATUS.Rate 的未知哨兵
constexpr qint32 kUnknownRate = static_cast<qint32>(0x80000000u);
// BATTERY_INFORMATION.Capabilities 的相对容量标志
constexpr quint32 kCapacityRelative = 0x40000000u;

bool isOnAcPower(quint32 powerState);
core::ChargeState chargeStateFromPowerState(quint32 powerState);

bool isUnknownRate(qint32 rawRate);

/// 归一化功率（mW）：Windows 原始"充电为正、放电为负"→ 本项目"放电为正、充电为负"。
/// 只应在数据转换边界调用一次。
double normalizeRateMw(qint32 rawRate);

/// 健康度（%）：两个容量都 > 0 才计算；不封顶 100（保留异常原始结果）。
std::optional<double> healthPercent(quint64 designedCapacity, quint64 fullChargedCapacity);

/// 容量是否为相对单位（BATTERY_CAPACITY_RELATIVE），此时不能标 mWh。
bool isRelativeCapacity(quint32 capabilities);

} // namespace pulse::platform