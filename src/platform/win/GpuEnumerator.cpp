#include "platform/win/GpuEnumerator.h"

#include <windows.h>

#include <dxgi1_2.h>

#include <setupapi.h>

#include <QRegularExpression>
#include <QStringList>

namespace pulse::platform {
namespace {

// 显示适配器设备类 GUID（devguid.h 的 GUID_DEVCLASS_DISPLAY，避免依赖 INITGUID 链接行为）
const GUID kDisplayClassGuid =
    {0x4d36e968, 0xe325, 0x11ce, {0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18}};

} // namespace
QString GpuAdapterInfo::pdhLuidPrefix() const
{
    return QStringLiteral("luid_0x%1_0x%2_phys_")
        .arg(QString::number(luidHigh, 16).rightJustified(8, QLatin1Char('0')))
        .arg(QString::number(luidLow, 16).rightJustified(8, QLatin1Char('0')));
}

QString gpuVendorName(quint32 vendorId)
{
    switch (vendorId) {
    case 0x10DE: return QStringLiteral("NVIDIA");
    case 0x8086: return QStringLiteral("Intel");
    case 0x1002: return QStringLiteral("AMD");
    case 0x1414: return QStringLiteral("Microsoft");
    default: break;
    }
    return QStringLiteral("Unknown");
}

namespace {

quint32 parseHexField(const QString &hardwareId, const QString &prefix)
{
    const QRegularExpression pattern(prefix + QStringLiteral("([0-9A-Fa-f]{4,8})"));
    const auto match = pattern.match(hardwareId);
    if (!match.hasMatch()) {
        return 0;
    }
    bool ok = false;
    const quint32 value = match.captured(1).toUInt(&ok, 16);
    return ok ? value : 0;
}

} // namespace

std::vector<DisplayPciIdentity> enumerateDisplayPciIdentities()
{
    std::vector<DisplayPciIdentity> result;

    HDEVINFO devices = ::SetupDiGetClassDevsW(&kDisplayClassGuid, nullptr, nullptr,
                                              DIGCF_PRESENT);
    if (devices == INVALID_HANDLE_VALUE) {
        return result;
    }

    SP_DEVINFO_DATA data{};
    data.cbSize = sizeof(data);

    for (DWORD index = 0; ::SetupDiEnumDeviceInfo(devices, index, &data) != FALSE; ++index) {
        DWORD type = 0;
        DWORD size = 0;
        DWORD busNumber = 0;
        DWORD address = 0;

        if (::SetupDiGetDeviceRegistryPropertyW(devices, &data, SPDRP_BUSNUMBER, &type,
                                                reinterpret_cast<PBYTE>(&busNumber),
                                                sizeof(busNumber), &size)
            == FALSE) {
            continue;
        }
        if (::SetupDiGetDeviceRegistryPropertyW(devices, &data, SPDRP_ADDRESS, &type,
                                                reinterpret_cast<PBYTE>(&address),
                                                sizeof(address), &size)
            == FALSE) {
            continue;
        }

        wchar_t hardwareId[512] = {};
        if (::SetupDiGetDeviceRegistryPropertyW(devices, &data, SPDRP_HARDWAREID, &type,
                                                reinterpret_cast<PBYTE>(hardwareId),
                                                sizeof(hardwareId), &size)
            == FALSE) {
            continue;
        }

        const QString id = QString::fromWCharArray(hardwareId);
        if (!id.startsWith(QStringLiteral("PCI"), Qt::CaseInsensitive)) {
            continue;
        }

        DisplayPciIdentity identity;
        identity.vendorId = static_cast<quint16>(parseHexField(id, QStringLiteral("VEN_")));
        identity.deviceId = static_cast<quint16>(parseHexField(id, QStringLiteral("DEV_")));
        identity.subSysId = parseHexField(id, QStringLiteral("SUBSYS_"));
        identity.bus = busNumber;
        identity.device = (address >> 16) & 0xFFFF;
        identity.function = address & 0xFFFF;
        if (identity.vendorId != 0) {
            result.push_back(identity);
        }
    }

    ::SetupDiDestroyDeviceInfoList(devices);
    return result;
}

void assignPciIdentities(std::vector<GpuAdapterInfo> &adapters,
                         const std::vector<DisplayPciIdentity> &identities)
{
    for (auto &adapter : adapters) {
        const DisplayPciIdentity *found = nullptr;
        int matches = 0;
        for (const auto &identity : identities) {
            if (identity.vendorId == adapter.vendorId && identity.deviceId == adapter.deviceId
                && identity.subSysId == adapter.subSysId) {
                found = &identity;
                ++matches;
            }
        }
        if (matches == 1 && found != nullptr) {
            adapter.hasPciIdentity = true;
            adapter.pciBus = found->bus;
            adapter.pciDevice = found->device;
            adapter.pciFunction = found->function;
        }
    }
}

std::vector<int> vendorOrdinals(const std::vector<GpuAdapterInfo> &adapters)
{
    std::vector<int> ordinals;
    ordinals.reserve(adapters.size());
    std::vector<quint32> seen;
    for (const auto &adapter : adapters) {
        int ordinal = 0;
        for (quint32 vendor : seen) {
            if (vendor == adapter.vendorId) {
                ++ordinal;
            }
        }
        seen.push_back(adapter.vendorId);
        ordinals.push_back(ordinal);
    }
    return ordinals;
}

core::GpuType gpuTypeForAdapter(quint32 vendorId, const QString &name)
{
    const QString lowered = name.toLower();

    // NVIDIA 在 Windows 上没有集成显卡产品线
    if (vendorId == 0x10DE) {
        return core::GpuType::Discrete;
    }

    if (vendorId == 0x8086) {
        // Intel Arc 为独立显卡；其余（UHD / Iris / Xe）为核显
        return lowered.contains(QStringLiteral("arc"))
                   ? core::GpuType::Discrete
                   : core::GpuType::Integrated;
    }

    if (vendorId == 0x1002) {
        // AMD 独显命名含 RX / Radeon Pro / FirePro；APU 通常为 "Radeon Graphics" / "Vega"
        if (lowered.contains(QStringLiteral("radeon rx"))
            || lowered.contains(QStringLiteral("radeon pro"))
            || lowered.contains(QStringLiteral("firepro"))) {
            return core::GpuType::Discrete;
        }
        if (lowered.contains(QStringLiteral("radeon")) || lowered.contains(QStringLiteral("vega"))) {
            return core::GpuType::Integrated;
        }
        return core::GpuType::Unknown;
    }

    return core::GpuType::Unknown;
}

std::vector<GpuAdapterInfo> enumerateGpuAdapters()
{
    std::vector<GpuAdapterInfo> adapters;

    IDXGIFactory1 *factory = nullptr;
    HRESULT hr = ::CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void **>(&factory));
    if (FAILED(hr) || factory == nullptr) {
        return adapters;
    }

    for (UINT index = 0;; ++index) {
        IDXGIAdapter1 *adapter = nullptr;
        hr = factory->EnumAdapters1(index, &adapter);
        if (hr == DXGI_ERROR_NOT_FOUND) {
            break;
        }
        if (FAILED(hr) || adapter == nullptr) {
            break;
        }

        DXGI_ADAPTER_DESC1 desc{};
        if (SUCCEEDED(adapter->GetDesc1(&desc))) {
            const bool isSoftware = (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0;
            if (!isSoftware) {
                GpuAdapterInfo info;
                info.name = QString::fromWCharArray(desc.Description).trimmed();
                info.vendorId = desc.VendorId;
                info.dedicatedVideoMemory = desc.DedicatedVideoMemory;
                info.sharedSystemMemory = desc.SharedSystemMemory;
                info.deviceId = desc.DeviceId;
                info.subSysId = desc.SubSysId;
                info.luidLow = desc.AdapterLuid.LowPart;
                info.luidHigh = static_cast<quint32>(desc.AdapterLuid.HighPart);
                adapters.push_back(info);
            }
        }

        adapter->Release();
    }

    factory->Release();
    return adapters;
}

} // namespace pulse::platform