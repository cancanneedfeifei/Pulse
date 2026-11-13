#pragma once

#include <optional>

#include <QString>
#include <QtGlobal>

#include "core/model/SystemSnapshot.h"

namespace pulse::platform {

/// NVMe SMART/Health 信息日志页（512 字节）的关键字段。
struct NvmeSmartLog {
    bool isValid = false;
    quint8 criticalWarning = 0;
    quint16 compositeKelvin = 0;
    quint8 percentageUsed = 0;
};

/// 解析日志页：长度不足 512 或指针为空 → isValid = false。
NvmeSmartLog parseNvmeSmartLog(const unsigned char *log, int length);

/// Kelvin → 摄氏。仅接受 273–423 K（对应 0–150 °C），其余返回 nullopt。
std::optional<double> celsiusFromKelvin(quint16 kelvin);

/// Critical Warning 位 → 健康状态；多位同时置位取最严重。
core::HealthState healthStateFromCriticalWarning(quint8 criticalWarning);

/// PDH "PhysicalDisk" 实例名 → 盘号。
/// "0 d:" → 0、"1 c:" → 1、"2 " → 2；"_total" / 空 / 非法 → nullopt。
std::optional<int> diskIndexFromPhysicalDiskInstance(const QString &instanceName);

} // namespace pulse::platform