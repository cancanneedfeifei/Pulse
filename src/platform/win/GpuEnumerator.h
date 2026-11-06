#pragma once

#include <vector>

#include <QString>
#include <QtGlobal>

namespace pulse::platform {

/// 一块物理 GPU 的静态信息。LUID 是匹配 PDH 计数器实例的唯一键。
struct GpuAdapterInfo {
    QString name;
    quint32 vendorId = 0;
    quint64 dedicatedVideoMemory = 0;
    quint32 luidLow = 0;
    quint32 luidHigh = 0;

    /// PDH 实例名中使用的 LUID 片段，如 "luid_0x00000000_0x00012067_phys_0"。
    QString pdhLuidPrefix() const;
};

/// 通过 DXGI 枚举硬件适配器（自动跳过软件适配器，如 Microsoft Basic Render）。
/// 失败时返回空 vector，不抛异常。
std::vector<GpuAdapterInfo> enumerateGpuAdapters();

/// 0x10DE NVIDIA / 0x8086 Intel / 0x1002 AMD；未知返回 "Unknown"。
QString gpuVendorName(quint32 vendorId);

} // namespace pulse::platform