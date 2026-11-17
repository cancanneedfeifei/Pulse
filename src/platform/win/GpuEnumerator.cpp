#include "platform/win/GpuEnumerator.h"

#include <windows.h>

#include <dxgi1_2.h>

#include <QStringList>

namespace pulse::platform {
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