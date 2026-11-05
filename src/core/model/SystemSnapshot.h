#pragma once

#include <vector>

#include <QMetaType>
#include <QString>
#include <QtGlobal>

#include "core/model/DataStatus.h"

namespace pulse::core {

struct CpuInfo {
    QString modelName;
    quint32 physicalCores = 0;
    quint32 logicalCores = 0;
    Metric<double> usagePercent;
    Metric<double> currentClockMHz;
    Metric<double> temperatureC;
    Metric<double> packagePowerW;
    std::vector<Metric<double>> perCoreUsagePercent;
};

struct GpuInfo {
    QString name;
    QString vendor;
    bool isPrimary = false;
    Metric<quint64> vramTotalBytes;
    Metric<quint64> vramUsedBytes;
    Metric<double> usagePercent;
    Metric<double> temperatureC;
    Metric<double> coreClockMHz;
    Metric<double> memoryClockMHz;
    Metric<double> powerW;
    Metric<double> fanPercent;
};

struct MemoryInfo {
    quint64 totalBytes = 0;
    Metric<quint64> usedBytes;
    Metric<quint64> availableBytes;
    Metric<double> usagePercent;
    Metric<quint64> committedBytes;
    Metric<quint64> cachedBytes;
};

struct StorageInfo {
    QString model;
    QString busType;
    QString mediaType;
    bool isSystemDrive = false;
    Metric<quint64> totalBytes;
    Metric<quint64> usedBytes;
    Metric<quint64> freeBytes;
    Metric<double> readBytesPerSec;
    Metric<double> writeBytesPerSec;
    Metric<double> temperatureC;
    Metric<double> healthPercent;
};

struct NetworkInfo {
    QString name;
    QString type;
    bool isUp = false;
    quint64 linkSpeedBps = 0;
    Metric<double> rxBytesPerSec;
    Metric<double> txBytesPerSec;
    Metric<quint64> totalRxBytes;
    Metric<quint64> totalTxBytes;
};

enum class ChargeState { Unknown, Charging, Discharging, Full, NotCharging };

struct PowerInfo {
    bool isBatteryPresent = false;
    bool isOnAcPower = true;
    ChargeState chargeState = ChargeState::Unknown;
    Metric<double> batteryPercent;
    Metric<qint64> secondsRemaining;
    Metric<double> batteryPowerW;
    Metric<double> batteryHealthPercent;
};

/// 一次完整的系统状态快照（ARCHITECTURE.md §6.2）。
struct SystemSnapshot {
    qint64 timestampMs = 0;
    CpuInfo cpu;
    std::vector<GpuInfo> gpus;
    MemoryInfo memory;
    std::vector<StorageInfo> drives;
    std::vector<NetworkInfo> network;
    PowerInfo power;
};

} // namespace pulse::core

Q_DECLARE_METATYPE(pulse::core::SystemSnapshot)
