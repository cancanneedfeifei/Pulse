#pragma once

#include <optional>
#include <vector>

#include <QString>

#include "core/model/SystemSnapshot.h"

namespace pulse::core {

/// GPU 采集契约。实现在 pulse_platform，装配在 app。
class IGpuProvider
{
public:
    virtual ~IGpuProvider() = default;

    virtual bool initialize(QString *error) = 0;
    virtual void sample(std::vector<GpuInfo> &out) = 0;
    virtual QString name() const = 0;
};

/// 厂商后端能提供的、Windows 通用 API 拿不到的传感器读数。
struct GpuSensorReading {
    std::optional<double> temperatureC;
    std::optional<double> powerW;
    std::optional<double> fanPercent;
    std::optional<double> coreClockMHz;
    std::optional<double> memoryClockMHz;
    // F2：显存（字节）。缺失表示该设备/接口不提供，调用方据此保持 Unavailable。
    std::optional<quint64> memoryTotalBytes;
    std::optional<quint64> memoryFreeBytes;
    std::optional<quint64> memoryUsedBytes;

    // F2.2：显存温度（NVML field 82 = NVML_FI_DEV_MEMORY_TEMP）
    std::optional<double> memoryTemperatureC;
    QString memoryTemperatureDetail;   ///< 不支持/失败原因（成功时为空）

    QString detail;   ///< 来源说明，如 "NVML (nvidia-smi 同源)"
};

/// 厂商传感器后端契约。实现在 pulse_hardware，通过 LoadLibraryW 动态加载厂商 DLL。
struct GpuDeviceKey {
    QString name;
    quint16 vendorId = 0;
    quint16 deviceId = 0;
    quint32 luidLow = 0;
    quint32 luidHigh = 0;

    /** P3: PCI 位置（总线/设备/功能），跨 API 的稳定设备身份。 */
    bool hasPciIdentity = false;
    quint32 pciBus = 0;
    quint32 pciDevice = 0;
    quint32 pciFunction = 0;
    int vendorOrdinal = 0;
};
class IGpuSensorBackend
{
public:
    virtual ~IGpuSensorBackend() = default;

    /// 加载厂商 DLL 并初始化。失败时写 error 并返回 false。
    virtual bool initialize(QString *error) = 0;

    /// 按 DXGI 设备名匹配并读取传感器。单项不支持时该字段留空，不影响其它项。
    /** 该后端负责的厂商 VendorId（0x10DE / 0x1002 / 0x8086）；0 表示不限制厂商。 */
    virtual quint32 vendorId() const { return 0; }

    /** 按设备名匹配并读取传感器（保留旧接口）。 */
    virtual bool readSensors(const QString &deviceName, GpuSensorReading *out) = 0;

    /** 按设备键匹配（默认退化为按名称匹配），便于同名多卡消歧。 */
    virtual bool readSensors(const GpuDeviceKey &key, GpuSensorReading *out)
    {
        return readSensors(key.name, out);
    }

    virtual QString name() const = 0;
};

} // namespace pulse::core