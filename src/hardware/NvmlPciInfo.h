#pragma once

#include <cstddef>

namespace pulse::hardware {

/// NVML nvmlPciInfo_t 的最小复刻（只用到身份字段）。
/// v2/v3 布局：busIdLegacy[16] + domain/bus/device/pciDeviceId/pciSubSystemId + busId[32]。
/// v1 只写前 36 字节，我们只读前五个字段，因此 v1/v2/v3 均可安全读取。
struct NvmlPciInfo {
    char busIdLegacy[16];
    unsigned int domain;
    unsigned int bus;
    unsigned int device;
    unsigned int pciDeviceId;
    unsigned int pciSubSystemId;
    char busId[32];
};

static_assert(offsetof(NvmlPciInfo, domain) == 16, "nvmlPciInfo_t.domain 偏移变化");
static_assert(offsetof(NvmlPciInfo, bus) == 20, "nvmlPciInfo_t.bus 偏移变化");
static_assert(offsetof(NvmlPciInfo, device) == 24, "nvmlPciInfo_t.device 偏移变化");
static_assert(offsetof(NvmlPciInfo, pciDeviceId) == 28, "nvmlPciInfo_t.pciDeviceId 偏移变化");
static_assert(offsetof(NvmlPciInfo, pciSubSystemId) == 32, "nvmlPciInfo_t.pciSubSystemId 偏移变化");

/// v1 写入的字节数（busIdLegacy + 5 个 unsigned int）。
inline constexpr std::size_t kNvmlPciV1Bytes = 36;

inline constexpr unsigned int kPciBusMax = 0xFF;
inline constexpr unsigned int kPciDeviceMax = 0x1F;

} // namespace pulse::hardware