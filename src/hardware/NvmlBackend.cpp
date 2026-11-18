#include "hardware/NvmlBackend.h"

#include <windows.h>

#include <cstddef>

#include "hardware/NvmlPciInfo.h"

#include <cstring>
#include <vector>

namespace pulse::hardware {
namespace {

// nvml.h 的最小声明，避免引入闭源头文件依赖
using nvmlReturn_t = int;
using nvmlDevice_t = struct nvmlDevice_st *;

constexpr nvmlReturn_t kNvmlSuccess = 0;
constexpr int kNvmlTemperatureGpu = 0;
constexpr int kNvmlClockGraphics = 0;
constexpr int kNvmlClockMemory = 2;

using nvmlInit_t = nvmlReturn_t (*)();
using nvmlShutdown_t = nvmlReturn_t (*)();
using nvmlDeviceGetCount_t = nvmlReturn_t (*)(unsigned int *);
using nvmlDeviceGetHandleByIndex_t = nvmlReturn_t (*)(unsigned int, nvmlDevice_t *);
using nvmlDeviceGetName_t = nvmlReturn_t (*)(nvmlDevice_t, char *, unsigned int);
using nvmlDeviceGetTemperature_t = nvmlReturn_t (*)(nvmlDevice_t, int, unsigned int *);
using nvmlDeviceGetPowerUsage_t = nvmlReturn_t (*)(nvmlDevice_t, unsigned int *);
using nvmlDeviceGetFanSpeed_t = nvmlReturn_t (*)(nvmlDevice_t, unsigned int *);
using nvmlDeviceGetClockInfo_t = nvmlReturn_t (*)(nvmlDevice_t, int, unsigned int *);
using nvmlPciInfo_st = pulse::hardware::NvmlPciInfo;
using nvmlDeviceGetPciInfo_t = nvmlReturn_t (*)(nvmlDevice_t, nvmlPciInfo_st *);

// F2：显存信息（字节）
struct nvmlMemory_st {
    unsigned long long total;
    unsigned long long free;
    unsigned long long used;
};
using nvmlDeviceGetMemoryInfo_t = nvmlReturn_t (*)(nvmlDevice_t, nvmlMemory_st *);

// F2：NVML field-value ABI（官方定义，字段顺序经文档确认）
//   fieldId, scopeId, timestamp, latencyUsec, valueType, nvmlReturn, value(union)
// NVML_FI_DEV_MEMORY_TEMP = 82
constexpr unsigned int kNvmlFiDevMemoryTemp = 82;

enum NvmlValueType : int {
    kNvmlValueDouble = 0,
    kNvmlValueUnsignedInt = 1,
    kNvmlValueUnsignedLong = 2,
    kNvmlValueUnsignedLongLong = 3,
    kNvmlValueSignedLongLong = 4,
    kNvmlValueSignedInt = 5,
    kNvmlValueUnsignedShort = 6,
};

union NvmlValue {
    unsigned int uiVal;
    int iVal;
    unsigned long ulVal;
    unsigned short usVal;
    unsigned long long ullVal;
    long long sllVal;
    double dVal;
};

struct NvmlFieldValue {
    unsigned int fieldId;
    unsigned int scopeId;
    long long timestamp;
    long long latencyUsec;
    int valueType;
    int nvmlReturn;
    NvmlValue value;
};
static_assert(sizeof(NvmlFieldValue) == 40, "nvmlFieldValue_t size mismatch");
static_assert(offsetof(NvmlFieldValue, value) == 32, "nvmlFieldValue_t value offset mismatch");

using nvmlDeviceGetFieldValues_t = nvmlReturn_t (*)(nvmlDevice_t, int, NvmlFieldValue *);



/// DXGI 名称带 "NVIDIA " 前缀，NVML 返回的不带；匹配前统一去掉厂商标记
QString normalizeDeviceName(QString name)
{
    name = name.trimmed().toLower();
    if (name.startsWith(QStringLiteral("nvidia "))) {
        name.remove(0, 7);
    }
    return name;
}

} // namespace

struct NvmlBackend::Impl {
    HMODULE module = nullptr;
    bool initialized = false;

    nvmlInit_t init = nullptr;
    nvmlShutdown_t shutdown = nullptr;
    nvmlDeviceGetCount_t deviceCount = nullptr;
    nvmlDeviceGetHandleByIndex_t deviceByIndex = nullptr;
    nvmlDeviceGetName_t deviceName = nullptr;
    nvmlDeviceGetTemperature_t temperature = nullptr;
    nvmlDeviceGetPowerUsage_t powerUsage = nullptr;
    nvmlDeviceGetFanSpeed_t fanSpeed = nullptr;
    nvmlDeviceGetClockInfo_t clockInfo = nullptr;
    nvmlDeviceGetPciInfo_t pciInfo = nullptr;
        nvmlDeviceGetMemoryInfo_t memory = nullptr;
        nvmlDeviceGetFieldValues_t fieldValues = nullptr;

    template <typename T>
    bool resolve(T *slot, const char *symbol)
    {
        FARPROC proc = ::GetProcAddress(module, symbol);
        static_assert(sizeof(T) == sizeof(FARPROC), "function pointer size mismatch");
        std::memcpy(slot, &proc, sizeof(proc));
        return *slot != nullptr;
    }
};

NvmlBackend::NvmlBackend()
    : m_impl(std::make_unique<Impl>())
{
}

NvmlBackend::~NvmlBackend()
{
    releaseModule();
}

QString NvmlBackend::name() const
{
    return QStringLiteral("nvml");
}

void NvmlBackend::releaseModule()
{
    // 顺序很重要：先让所有函数指针失效，再释放模块，避免悬空调用
    if (m_impl->initialized && m_impl->shutdown != nullptr) {
        m_impl->shutdown();
    }
    m_impl->initialized = false;

    m_impl->init = nullptr;
    m_impl->shutdown = nullptr;
    m_impl->deviceCount = nullptr;
    m_impl->deviceByIndex = nullptr;
    m_impl->deviceName = nullptr;
    m_impl->temperature = nullptr;
    m_impl->powerUsage = nullptr;
    m_impl->fanSpeed = nullptr;
    m_impl->clockInfo = nullptr;
    m_impl->pciInfo = nullptr;
    m_impl->memory = nullptr;
    m_impl->fieldValues = nullptr;

    if (m_impl->module != nullptr) {
        ::FreeLibrary(m_impl->module);
        m_impl->module = nullptr;
    }
}

bool NvmlBackend::initialize(QString *error)
{
    if (m_impl->initialized) {
        return true;   // 幂等：已初始化直接成功
    }
    releaseModule();   // 清理上一次失败可能残留的模块与指针

    // nvml.dll 由 NVIDIA 驱动安装到 System32，不做链接期依赖
    m_impl->module = ::LoadLibraryW(L"nvml.dll");
    if (m_impl->module == nullptr) {
        if (error != nullptr) {
            *error = QStringLiteral("nvml.dll not available (no NVIDIA driver)");
        }
        return false;
    }

    const bool symbolsOk =
        m_impl->resolve(&m_impl->init, "nvmlInit_v2")
        && m_impl->resolve(&m_impl->shutdown, "nvmlShutdown")
        && m_impl->resolve(&m_impl->deviceCount, "nvmlDeviceGetCount_v2")
        && m_impl->resolve(&m_impl->deviceByIndex, "nvmlDeviceGetHandleByIndex_v2")
        && m_impl->resolve(&m_impl->deviceName, "nvmlDeviceGetName")
        && m_impl->resolve(&m_impl->temperature, "nvmlDeviceGetTemperature")
        && m_impl->resolve(&m_impl->powerUsage, "nvmlDeviceGetPowerUsage")
        && m_impl->resolve(&m_impl->fanSpeed, "nvmlDeviceGetFanSpeed")
        && m_impl->resolve(&m_impl->clockInfo, "nvmlDeviceGetClockInfo");

    // PCI 信息是可选的：老驱动可能只导出 v1 名称，缺失时退回名称匹配
    if (m_impl->pciInfo == nullptr) {
        if (!m_impl->resolve(&m_impl->pciInfo, "nvmlDeviceGetPciInfo_v3")) {
            m_impl->resolve(&m_impl->pciInfo, "nvmlDeviceGetPciInfo");
        }
    }
    // 显存信息为可选符号：老驱动缺失时其它指标照常
    if (m_impl->memory == nullptr) {
        m_impl->resolve(&m_impl->memory, "nvmlDeviceGetMemoryInfo");
    }
    // 显存温度为可选能力：字段值 API 缺失时其它指标照常
    if (m_impl->fieldValues == nullptr) {
        m_impl->resolve(&m_impl->fieldValues, "nvmlDeviceGetFieldValues");
    }

    if (!symbolsOk) {
        if (error != nullptr) {
            *error = QStringLiteral("nvml.dll is missing expected symbols");
        }
        releaseModule();
        return false;
    }

    if (m_impl->init() != kNvmlSuccess) {
        if (error != nullptr) {
            *error = QStringLiteral("nvmlInit_v2 failed");
        }
        releaseModule();
        return false;
    }

    m_impl->initialized = true;
    return true;
}

bool NvmlBackend::readSensors(const QString &deviceName, core::GpuSensorReading *out)
{
    if (!m_impl->initialized || out == nullptr) {
        return false;
    }

    unsigned int count = 0;
    if (m_impl->deviceCount(&count) != kNvmlSuccess || count == 0) {
        return false;
    }

    nvmlDevice_t device = nullptr;
    bool matched = false;
    for (unsigned int index = 0; index < count; ++index) {
        nvmlDevice_t candidate = nullptr;
        if (m_impl->deviceByIndex(index, &candidate) != kNvmlSuccess || candidate == nullptr) {
            continue;
        }
        char buffer[96] = {};
        if (m_impl->deviceName(candidate, buffer, sizeof(buffer)) != kNvmlSuccess) {
            continue;
        }
        const QString candidateName = QString::fromLatin1(buffer).trimmed();
        if (normalizeDeviceName(candidateName) == normalizeDeviceName(deviceName)) {
            device = candidate;
            matched = true;
            break;
        }
    }

    if (!matched) {
        return false;
    }

    return readDevice(device, out);
}

bool NvmlBackend::readDevice(void *deviceHandle, core::GpuSensorReading *out)
{
    if (out == nullptr || deviceHandle == nullptr) {
        return false;
    }
    auto device = static_cast<nvmlDevice_t>(deviceHandle);

    out->detail = QStringLiteral("NVML (nvidia-smi 同源)");

    if (m_impl->memory != nullptr) {
        nvmlMemory_st memory{};
        if (m_impl->memory(device, &memory) == kNvmlSuccess && memory.total > 0) {
            out->memoryTotalBytes = static_cast<quint64>(memory.total);
            out->memoryFreeBytes = static_cast<quint64>(memory.free);
            out->memoryUsedBytes = static_cast<quint64>(memory.used);
        }
    }

    // F2：显存温度（NVML_FI_DEV_MEMORY_TEMP = 82），逐项独立降级
    out->memoryTemperatureDetail.clear();
    if (m_impl->fieldValues == nullptr) {
        out->memoryTemperatureDetail = QStringLiteral("NVML lacks nvmlDeviceGetFieldValues");
    } else {
        NvmlFieldValue field{};
        field.fieldId = kNvmlFiDevMemoryTemp;
        field.scopeId = 0;

        const nvmlReturn_t callResult = m_impl->fieldValues(device, 1, &field);
        if (callResult != kNvmlSuccess) {
            out->memoryTemperatureDetail =
                QStringLiteral("nvmlDeviceGetFieldValues failed (%1)").arg(static_cast<int>(callResult));
        } else if (field.nvmlReturn != kNvmlSuccess) {
            out->memoryTemperatureDetail =
                QStringLiteral("memory temperature unsupported (%1)").arg(field.nvmlReturn);
        } else {
            double celsius = 0.0;
            bool decoded = false;
            switch (field.valueType) {
            case kNvmlValueDouble: celsius = field.value.dVal; decoded = true; break;
            case kNvmlValueUnsignedInt: celsius = static_cast<double>(field.value.uiVal); decoded = true; break;
            case kNvmlValueUnsignedLong: celsius = static_cast<double>(field.value.ulVal); decoded = true; break;
            case kNvmlValueUnsignedLongLong: celsius = static_cast<double>(field.value.ullVal); decoded = true; break;
            case kNvmlValueSignedLongLong: celsius = static_cast<double>(field.value.sllVal); decoded = true; break;
            case kNvmlValueSignedInt: celsius = static_cast<double>(field.value.iVal); decoded = true; break;
            case kNvmlValueUnsignedShort: celsius = static_cast<double>(field.value.usVal); decoded = true; break;
            default:
                out->memoryTemperatureDetail =
                    QStringLiteral("unsupported value type (%1)").arg(field.valueType);
                break;
            }
            if (decoded) {
                out->memoryTemperatureC = celsius;
            }
        }
    }

    // 每一项独立降级：不支持就留空，不影响其他传感器
    unsigned int temperature = 0;
    if (m_impl->temperature(device, kNvmlTemperatureGpu, &temperature) == kNvmlSuccess) {
        out->temperatureC = static_cast<double>(temperature);
    }

    unsigned int powerMw = 0;
    if (m_impl->powerUsage(device, &powerMw) == kNvmlSuccess) {
        out->powerW = static_cast<double>(powerMw) / 1000.0;
    }

    unsigned int fan = 0;
    if (m_impl->fanSpeed(device, &fan) == kNvmlSuccess) {
        out->fanPercent = static_cast<double>(fan);
    }

    unsigned int coreClock = 0;
    if (m_impl->clockInfo(device, kNvmlClockGraphics, &coreClock) == kNvmlSuccess) {
        out->coreClockMHz = static_cast<double>(coreClock);
    }

    unsigned int memClock = 0;
    if (m_impl->clockInfo(device, kNvmlClockMemory, &memClock) == kNvmlSuccess) {
        out->memoryClockMHz = static_cast<double>(memClock);
    }

    return true;
}

bool NvmlBackend::readSensors(const core::GpuDeviceKey &key, core::GpuSensorReading *out)
{
    if (!m_impl->initialized || out == nullptr) {
        return false;
    }

    // 没有 PCI 身份（同型号多卡无法唯一确定）→ 退回名称匹配
    if (!key.hasPciIdentity || m_impl->pciInfo == nullptr) {
        return readSensors(key.name, out);
    }

    unsigned int count = 0;
    if (m_impl->deviceCount(&count) != kNvmlSuccess || count == 0) {
        return false;
    }

    for (unsigned int index = 0; index < count; ++index) {
        nvmlDevice_t candidate = nullptr;
        if (m_impl->deviceByIndex(index, &candidate) != kNvmlSuccess || candidate == nullptr) {
            continue;
        }

        nvmlPciInfo_st pci{};
        if (m_impl->pciInfo(candidate, &pci) != kNvmlSuccess) {
            continue;
        }
        // Windows GPU 的 PCI 域恒为 0；出现非预期域说明假设不成立，按“不匹配”处理，
        // 宁可没有数据，也不把不同域的设备错误合并。
        if (pci.domain != 0) {
            continue;
        }
        // 范围校验：PCI 总线 8 位、设备号 5 位（function 对 GPU 恒为 0，不参与比较）
        if (pci.bus > 0xFF || pci.device > 0x1F) {
            continue;
        }
        if (key.pciBus > 0xFF || key.pciDevice > 0x1F) {
            return false;
        }
        if (pci.bus != key.pciBus || pci.device != key.pciDevice) {
            continue;
        }

        return readDevice(candidate, out);   // 命中唯一 BDF
    }

    // 有 PCI 身份但没有任何设备命中：宁可不给数据，也不猜
    return false;
}

} // namespace pulse::hardware