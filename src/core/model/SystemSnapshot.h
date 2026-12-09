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

/// GPU 形态。Unknown 表示现有设备信息不足以判断，不得臆测。
enum class GpuType { Unknown, Integrated, Discrete };

/// 单个传感器指标的状态（与数值分离，detail 只放诊断信息）。
enum class SensorStatus { Unknown, Supported, Unsupported, Unavailable, PermissionDenied, Error };

struct GpuSensorState {
    SensorStatus status = SensorStatus::Unknown;
    QString detail;
};

struct GpuInfo {
    QString name;
    QString vendor;
    quint16 vendorId = 0;
    quint16 deviceId = 0;
    GpuType type = GpuType::Unknown;
    bool isPrimary = false;
    Metric<quint64> vramTotalBytes;
    Metric<quint64> vramUsedBytes;
    Metric<quint64> vramFreeBytes;      ///< F2：剩余显存（NVML free；无 NVML 时由 total-used 推导）
    Metric<double> usagePercent;
    Metric<double> temperatureC;
    Metric<double> coreClockMHz;
    Metric<double> memoryClockMHz;
    Metric<double> powerW;
    Metric<double> fanPercent;

    // ---- P1 扩展：显存口径拆分（专用 vs 共享，容量 vs 已用）----
    Metric<quint64> sharedMemoryLimitBytes;   ///< DXGI SharedSystemMemory（上限，不是占用）
    Metric<quint64> sharedMemoryUsedBytes;    ///< 共享内存已用（当前无可靠来源 → Unavailable）
    Metric<double> memoryUsagePercent;        ///< 专用显存已用 / 专用容量
    Metric<double> memoryTemperatureC;        ///< 显存温度（厂商 API，部分型号）

    // ---- P1 扩展：指标状态（数值仍在上面的 Metric 中）----
    GpuSensorState usageStatus;
    GpuSensorState memoryStatus;
    GpuSensorState temperatureStatus;
    GpuSensorState powerStatus;
    GpuSensorState clockStatus;
    GpuSensorState fanStatus;
    GpuSensorState memoryTemperatureStatus;
};

struct MemoryInfo {
    quint64 totalBytes = 0;
    Metric<quint64> usedBytes;
    Metric<quint64> availableBytes;
    Metric<double> usagePercent;
    Metric<quint64> committedBytes;
    Metric<quint64> cachedBytes;
};

/// 介质类型：SSD / HDD / 无法判定。
enum class MediaKind { Unknown, Ssd, Hdd };

/// 硬盘健康状态（语义化，非百分比）。
enum class HealthState { Unknown, Good, Warning, Critical };

/// 健康状态 + 原始告警字节（便于诊断与回归）。
struct DiskHealth {
    HealthState state = HealthState::Unknown;
    quint8 rawCriticalWarning = 0;
    quint8 percentageUsed = 0;
    QString detail;
};

/// 一块物理磁盘。温度/健康/读写速度只在这里统计一次。
struct PhysicalDiskInfo {
    int index = 0;                 ///< PhysicalDriveN 的 N
    QString model;
    QString busType;               ///< 展示用：NVMe / SATA / USB / RAID
    MediaKind media = MediaKind::Unknown;
    quint64 totalBytes = 0;

    Metric<double> temperatureC;
    qint64 temperatureSampledAtMs = 0;   ///< 上次**成功**采样时间（epoch ms，0=从未）

    DiskHealth health;
    qint64 healthSampledAtMs = 0;        ///< 上次**成功**采样时间

    Metric<double> readBytesPerSec;
    Metric<double> writeBytesPerSec;
};

/// 一个逻辑卷。跨盘卷只存一份，通过 diskIndices 表达归属。
struct VolumeInfo {
    QString mountPoint;            ///< "C:\"
    QString label;
    quint64 totalBytes = 0;
    quint64 freeBytes = 0;
    std::vector<int> diskIndices;  ///< 落在哪些物理盘（可能多于一个）
};

/// Wi-Fi 频段。Unknown = 有线网卡 / 未连接 / 判定不了。
enum class WifiBand { Unknown, Band2_4GHz, Band5GHz, Band6GHz };

/// 频段展示名（UI 与日志共用，只此一处）。
inline QString wifiBandName(WifiBand band)
{
    switch (band) {
    case WifiBand::Band2_4GHz: return QStringLiteral("2.4 GHz");
    case WifiBand::Band5GHz: return QStringLiteral("5 GHz");
    case WifiBand::Band6GHz: return QStringLiteral("6 GHz");
    case WifiBand::Unknown: break;
    }
    return QStringLiteral("未知");
}

/// 5 GHz / 6 GHz 视为"优选频段"。
inline bool isPreferredWifiBand(WifiBand band)
{
    return band == WifiBand::Band5GHz || band == WifiBand::Band6GHz;
}

struct NetworkInfo {
    QString name;
    QString type;
    bool isUp = false;
    quint64 linkSpeedBps = 0;
    Metric<double> rxBytesPerSec;
    Metric<double> txBytesPerSec;
    Metric<quint64> totalRxBytes;   ///< 本程序会话累计
    Metric<quint64> totalTxBytes;   ///< 本程序会话累计

    // ---- Wi-Fi 链路（有线网卡保持默认值）----
    bool isWireless = false;
    QString ssid;
    QString radioType;          ///< "802.11n" / "802.11ac" / "802.11ax"，未知为空
    quint32 channel = 0;
    WifiBand band = WifiBand::Unknown;
    quint32 phyRxRateKbps = 0;  ///< 协商速率（不是实时吞吐）
    quint32 phyTxRateKbps = 0;
    quint32 signalQuality = 0;  ///< 0..100
    bool bandPreferred = false; ///< 5 GHz/6 GHz 时为 true
};

/// 系统代理模式（HKCU\...\Internet Settings）。
enum class ProxyMode { Disabled, Manual, AutoConfig };

/// 连接状态：系统代理 + 默认路由。只读，不发起外网请求。
/// 代理软件非正常退出后，ProxyEnable 会残留在注册表里，此时所有走系统代理的
/// 请求都会失败（WinHTTP 12029），这个结构用来把该状态显式暴露给 UI。
struct ConnectivityInfo {
    ProxyMode proxyMode = ProxyMode::Disabled;
    QString proxyServer;          ///< 手动代理 "host:port"；AutoConfig 时为空
    bool proxyReachable = false;  ///< 仅 Manual 有意义：TCP 连接是否成功
    bool hasDefaultRoute = false;
    QString gatewayAddress;       ///< 默认网关，未知为空
    qint64 checkedAtMs = 0;       ///< 最近一次探测时刻
};

enum class ChargeState { Unknown, Charging, Discharging, Full, NotCharging };

struct PowerInfo {
    bool isBatteryPresent = false;
    bool isOnAcPower = true;
    ChargeState chargeState = ChargeState::Unknown;

    int batteryCount = 0;                        ///< 枚举到的电池设备数
    Metric<double> batteryPercent;
    Metric<qint64> secondsRemaining;             ///< AC 供电时 Unavailable（UI 显示 "—"）
    Metric<double> batteryPowerW;                ///< 归一化：放电为正、充电为负
    Metric<double> rawRateMW;                    ///< 驱动原始符号（充电为正），供诊断
    Metric<double> batteryHealthPercent;         ///< 加权：ΣFullCharged / ΣDesigned
    Metric<quint64> designedCapacityMWh;
    Metric<quint64> fullChargedCapacityMWh;
    Metric<quint64> cycleCount;
    Metric<double> currentCapacityMWh;
    Metric<double> voltageV;
};

/// 一次完整的系统状态快照（ARCHITECTURE.md §6.2）。
struct SystemSnapshot {
    qint64 timestampMs = 0;
    CpuInfo cpu;
    std::vector<GpuInfo> gpus;
    MemoryInfo memory;
    std::vector<PhysicalDiskInfo> physicalDisks;
    std::vector<VolumeInfo> volumes;
    std::vector<NetworkInfo> network;
    ConnectivityInfo connectivity;
    PowerInfo power;
};

} // namespace pulse::core

Q_DECLARE_METATYPE(pulse::core::SystemSnapshot)
Q_DECLARE_METATYPE(pulse::core::ConnectivityInfo)