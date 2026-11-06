#include "platform/win/GpuEnumerator.h"

#include <windows.h>

#include <dxgi1_2.h>

#include <QStringList>

namespace pulse::platform {
namespace {

QString hresultText(const char *what, HRESULT hr)
{
    return QStringLiteral("%1 failed (0x%2)")
        .arg(QString::fromLatin1(what), QString::number(static_cast<quint32>(hr), 16));
}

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