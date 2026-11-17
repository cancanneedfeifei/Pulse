#pragma once

#include <vector>

#include <QString>
#include <QtGlobal>

#include "core/model/SystemSnapshot.h"

namespace pulse::platform {

/// 一块物理 GPU 的静态信息。LUID 是匹配 PDH 计数器实例的唯一键。
struct GpuAdapterInfo {
    QString name;
    quint32 vendorId = 0;
    quint64 dedicatedVideoMemory = 0;
    quint64 sharedSystemMemory = 0;
    quint32 luidLow = 0;
    quint32 luidHigh = 0;
    quint16 deviceId = 0;
    quint32 subSysId = 0;
    bool hasPciIdentity = false;
    quint32 pciBus = 0;
    quint32 pciDevice = 0;
    quint32 pciFunction = 0;

    /// PDH 实例名中使用的 LUID 片段，如 "luid_0x00000000_0x00012067_phys_0"。
    QString pdhLuidPrefix() const;
};

/// 通过 DXGI 枚举硬件适配器（自动跳过软件适配器，如 Microsoft Basic Render）。
/// 失败时返回空 vector，不抛异常。
std::vector<GpuAdapterInfo> enumerateGpuAdapters();

/// 0x10DE NVIDIA / 0x8086 Intel / 0x1002 AMD；未知返回 "Unknown"。
QString gpuVendorName(quint32 vendorId);

/// 每块适配器在同厂商内的 0-based 序号（按枚举顺序）。
/// 用于在厂商后端返回同名设备时区分第二块及之后的 GPU。
std::vector<int> vendorOrdinals(const std::vector<GpuAdapterInfo> &adapters);

/// 显示类设备的 PCI 位置（来自 SetupAPI 的 BUSNUMBER / ADDRESS，非字符串解析）。
struct DisplayPciIdentity {
    quint16 vendorId = 0;
    quint16 deviceId = 0;
    quint32 subSysId = 0;
    quint32 bus = 0;
    quint32 device = 0;
    quint32 function = 0;
};

/// 枚举当前显示类设备的 PCI 身份（普通权限，只读）。
std::vector<DisplayPciIdentity> enumerateDisplayPciIdentities();

/// 把 PCI 位置分配给 DXGI 适配器：仅当 (VendorId, DeviceId, SubSysId) 唯一命中时才赋值，
/// 同型号多卡（三元组重复）保持"身份未知"，交由上层安全降级，绝不猜测。
void assignPciIdentities(std::vector<GpuAdapterInfo> &adapters,
                         const std::vector<DisplayPciIdentity> &identities);

/// 依据厂商与设备名推断 GPU 形态（纯函数，可单测）。
/// 说明：MinGW 不提供 dxcore.h，无法读取 DXCore 的 IsIntegrated 属性；
/// 这里用"厂商 + 设备名"判定，判定不了时返回 Unknown，绝不依赖显存大小。
core::GpuType gpuTypeForAdapter(quint32 vendorId, const QString &name);

} // namespace pulse::platform