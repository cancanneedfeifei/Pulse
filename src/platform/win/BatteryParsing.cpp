#include "platform/win/BatteryParsing.h"

#include <QDateTime>
#include <QString>

namespace pulse::platform {

bool isOnAcPower(quint32 powerState)
{
    return (powerState & kPowerOnLine) != 0;
}

core::ChargeState chargeStateFromPowerState(quint32 powerState)
{
    // 位标志必须逐位判断：0x01 只是"AC 可用"，不代表在充电
    if ((powerState & kPowerCharging) != 0) {
        return core::ChargeState::Charging;
    }
    if ((powerState & kPowerDischarging) != 0) {
        return core::ChargeState::Discharging;
    }
    if ((powerState & kPowerOnLine) != 0) {
        return core::ChargeState::NotCharging;
    }
    return core::ChargeState::Unknown;
}

bool isUnknownRate(qint32 rawRate)
{
    return rawRate == kUnknownRate;
}

double normalizeRateMw(qint32 rawRate)
{
    return -static_cast<double>(rawRate);
}

std::optional<double> healthPercent(quint64 designedCapacity, quint64 fullChargedCapacity)
{
    if (designedCapacity == 0 || fullChargedCapacity == 0) {
        return std::nullopt;
    }
    // 先转 double，避免整数除法；不封顶，异常值原样返回并由调用方记录
    return static_cast<double>(fullChargedCapacity) / static_cast<double>(designedCapacity) * 100.0;
}

bool isRelativeCapacity(quint32 capabilities)
{
    return (capabilities & kCapacityRelative) != 0;
}

namespace {

QString formatTime(qint64 epochMs)
{
    return QDateTime::fromMSecsSinceEpoch(epochMs).toString(QStringLiteral("HH:mm:ss"));
}

QString failureText(int win32Error)
{
    if (win32Error == 0) {
        return QString();
    }
    return QStringLiteral("QueryFailed (%1)").arg(win32Error);
}

} // namespace

bool isInfoQueryDue(const BatteryInfoState &state, qint64 nowMs, qint64 intervalMs)
{
    if (state.lastAttemptMs == 0) {
        return true;
    }
    return (nowMs - state.lastAttemptMs) >= intervalMs;
}

void recordInfoSuccess(BatteryInfoState &state, quint64 designedMWh, quint64 fullChargedMWh,
                       quint64 cycleCount, qint64 nowMs)
{
    state.hasValue = true;
    state.designedMWh = designedMWh;
    state.fullChargedMWh = fullChargedMWh;
    state.cycleCount = cycleCount;
    state.lastAttemptMs = nowMs;
    state.lastSuccessMs = nowMs;
    state.lastError = 0;
}

void recordInfoFailure(BatteryInfoState &state, qint64 nowMs, int win32Error)
{
    state.lastAttemptMs = nowMs;   // 失败也计入，避免每帧重试
    state.lastError = win32Error;
    // 保留 hasValue / 容量 / lastSuccessMs（用作 Stale 的数据年龄）
}

InfoOutcome infoOutcome(const BatteryInfoState &state, qint64 nowMs, qint64 intervalMs,
                        bool sampledThisFrame)
{
    InfoOutcome outcome;

    if (!state.hasValue) {
        if (state.lastError != 0) {
            outcome.status = core::DataStatus::Unavailable;
            outcome.detail = failureText(state.lastError);
        } else {
            outcome.status = core::DataStatus::Unavailable;
            outcome.detail = QStringLiteral("not sampled yet");
        }
        return outcome;
    }

    // 本轮刚采过：成功 → Available；失败 → Stale（保留旧值）
    if (sampledThisFrame) {
        if (state.lastError == 0) {
            outcome.status = core::DataStatus::Available;
            outcome.detail = QStringLiteral("BatteryIOCTL");
        } else {
            outcome.status = core::DataStatus::Stale;
            outcome.detail = QStringLiteral("%1 | last sampled %2")
                                 .arg(failureText(state.lastError), formatTime(state.lastSuccessMs));
        }
        return outcome;
    }

    const bool due = isInfoQueryDue(state, nowMs, intervalMs);
    if (!due) {
        outcome.status = core::DataStatus::Stale;
        const QString failure = failureText(state.lastError);
        outcome.detail = failure.isEmpty()
                             ? QStringLiteral("Throttled (30s) | last sampled %1").arg(formatTime(state.lastSuccessMs))
                             : QStringLiteral("%1 | last sampled %2").arg(failure, formatTime(state.lastSuccessMs));
        return outcome;
    }

    // 到期且上一轮成功：本轮调用方应已重新采样
    if (state.lastError != 0) {
        outcome.status = core::DataStatus::Stale;
        outcome.detail = QStringLiteral("%1 | last sampled %2")
                             .arg(failureText(state.lastError), formatTime(state.lastSuccessMs));
        return outcome;
    }

    outcome.status = core::DataStatus::Available;
    outcome.detail = QStringLiteral("BatteryIOCTL");
    return outcome;
}

} // namespace pulse::platform