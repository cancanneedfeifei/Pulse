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

// ---- 电池信息查询的节流 / 失败 / 过期状态机（纯逻辑，可单测）----
struct BatteryInfoState {
    bool hasValue = false;
    quint64 designedMWh = 0;
    quint64 fullChargedMWh = 0;
    quint64 cycleCount = 0;
    qint64 lastAttemptMs = 0;   ///< 最后一次**尝试**（含失败）
    qint64 lastSuccessMs = 0;   ///< 最后一次**成功**
    int lastError = 0;          ///< 最近一次失败的 Win32 错误码；0 = 无错误
};

struct InfoOutcome {
    core::DataStatus status = core::DataStatus::Loading;
    QString detail;
};

/// 是否到了该重新查询的时刻（首帧或超过间隔）。
bool isInfoQueryDue(const BatteryInfoState &state, qint64 nowMs, qint64 intervalMs);

void recordInfoSuccess(BatteryInfoState &state, quint64 designedMWh, quint64 fullChargedMWh,
                       quint64 cycleCount, qint64 nowMs);
void recordInfoFailure(BatteryInfoState &state, qint64 nowMs, int win32Error);

/// 由状态推导本次对外呈现的 status/detail：
///   未到期且无错误 → Stale(Throttled)
///   未到期但有错误 → Stale(QueryFailed)
///   有值且到期    → Available
///   无值          → Unavailable(失败原因 / 尚未采样)
/// sampledThisFrame：本轮是否真的执行了查询（决定 Available 与 Stale 的区分）。
InfoOutcome infoOutcome(const BatteryInfoState &state, qint64 nowMs, qint64 intervalMs,
                        bool sampledThisFrame);

} // namespace pulse::platform