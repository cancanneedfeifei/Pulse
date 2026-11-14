#include "platform/win/BatteryParsing.h"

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

} // namespace pulse::platform