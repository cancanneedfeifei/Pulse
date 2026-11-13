#include "platform/win/StorageProvider.h"

#include <windows.h>
#include <winioctl.h>

#include <map>
#include <utility>

#include <QDateTime>

#include "platform/win/PdhQuery.h"
#include "platform/win/StorageParsing.h"

namespace pulse::platform {
namespace {

// ---- NVMe 协议专用查询所需的最小结构（避免依赖 WDK 头文件）----
constexpr ULONG kStorageDeviceProtocolSpecificProperty = 49;
constexpr ULONG kProtocolTypeNvme = 3;
constexpr ULONG kDataTypeNvmeLogPage = 2;
constexpr ULONG kNvmeLogPageSmartHealth = 0x02;

struct ProtocolSpecificData {
    ULONG ProtocolType;
    ULONG DataType;
    ULONG ProtocolDataRequestValue;
    ULONG ProtocolDataRequestSubValue;
    ULONG ProtocolDataOffset;
    ULONG ProtocolDataLength;
    ULONG FixedProtocolReturnData;
    ULONG ProtocolDataRequestSubValue2;
    ULONG ProtocolDataRequestSubValue3;
    ULONG ProtocolDataRequestSubValue4;
};

constexpr qint64 kTemperatureIntervalMs = 4000;
constexpr qint64 kHealthIntervalMs = 15000;

QString busTypeName(int busType)
{
    switch (busType) {
    case BusTypeNvme: return QStringLiteral("NVMe");
    case BusTypeSata: return QStringLiteral("SATA");
    case BusTypeAta: return QStringLiteral("ATA");
    case BusTypeUsb: return QStringLiteral("USB");
    case BusTypeRAID: return QStringLiteral("RAID");
    case BusTypeScsi: return QStringLiteral("SCSI");
    case BusTypeVirtual: return QStringLiteral("Virtual");
    default: break;
    }
    return QStringLiteral("Bus %1").arg(busType);
}

QString win32Reason(const char *what, DWORD code)
{
    return QStringLiteral("%1 (%2) | %3")
        .arg(QString::fromLatin1(what), QString::number(code), QString::fromLatin1(
            code == ERROR_ACCESS_DENIED ? "access denied, needs administrator"
            : code == ERROR_INVALID_FUNCTION ? "unsupported by device"
            : code == ERROR_NOT_SUPPORTED ? "not supported"
                                             : "query failed"));
}

struct DiskStatic {
    int index = 0;
    int busType = 0;
    QString model;
    QString busTypeName;
    core::MediaKind media = core::MediaKind::Unknown;
    quint64 totalBytes = 0;
};

struct DiskRuntime {
    HANDLE handle = INVALID_HANDLE_VALUE;
    qint64 lastTemperatureAttemptMs = 0;
    qint64 lastHealthAttemptMs = 0;
    core::Metric<double> temperature;
    qint64 temperatureAtMs = 0;
    core::DiskHealth health;
    qint64 healthAtMs = 0;
};

/// 读取 NVMe SMART/Health 日志页。
bool queryNvmeSmart(HANDLE handle, NvmeSmartLog *out, QString *error)
{
    unsigned char inBuffer[sizeof(STORAGE_PROPERTY_QUERY) + sizeof(ProtocolSpecificData) + 64] = {};
    auto *query = reinterpret_cast<STORAGE_PROPERTY_QUERY *>(inBuffer);
    query->PropertyId = static_cast<STORAGE_PROPERTY_ID>(kStorageDeviceProtocolSpecificProperty);
    query->QueryType = PropertyStandardQuery;

    auto *protocol = reinterpret_cast<ProtocolSpecificData *>(query->AdditionalParameters);
    protocol->ProtocolType = kProtocolTypeNvme;
    protocol->DataType = kDataTypeNvmeLogPage;
    protocol->ProtocolDataRequestValue = kNvmeLogPageSmartHealth;
    protocol->ProtocolDataOffset = sizeof(ProtocolSpecificData);
    protocol->ProtocolDataLength = 512;

    const DWORD inSize = static_cast<DWORD>(sizeof(STORAGE_PROPERTY_QUERY) - 1
                                            + sizeof(ProtocolSpecificData) + 64);

    unsigned char outBuffer[8 + sizeof(ProtocolSpecificData) + 512 + 64] = {};
    DWORD returned = 0;

    if (::DeviceIoControl(handle, IOCTL_STORAGE_QUERY_PROPERTY, inBuffer, inSize,
                          outBuffer, sizeof(outBuffer), &returned, nullptr)
        == FALSE) {
        if (error != nullptr) {
            *error = win32Reason("NVMe SMART", ::GetLastError());
        }
        return false;
    }

    // 返回 STORAGE_PROTOCOL_DATA_DESCRIPTOR: Version(4) + Size(4) + ProtocolSpecificData
    auto *result = reinterpret_cast<ProtocolSpecificData *>(outBuffer + 8);
    const int dataLength = static_cast<int>(result->ProtocolDataLength > 512 ? 512 : result->ProtocolDataLength);
    const auto parsed = parseNvmeSmartLog(outBuffer + 8 + result->ProtocolDataOffset, dataLength);
    if (!parsed.isValid) {
        if (error != nullptr) {
            *error = QStringLiteral("SMART log invalid length");
        }
        return false;
    }

    if (out != nullptr) {
        *out = parsed;
    }
    return true;
}

/// SATA SMART：本机不可验证；失败时把 Win32 原因带回。
bool querySataSmart(HANDLE handle, int driveNumber, QString *error)
{
    SENDCMDINPARAMS in{};
    in.cBufferSize = 512;
    in.irDriveRegs.bCommandReg = 0xB0;
    in.irDriveRegs.bFeaturesReg = 0xD0;
    in.irDriveRegs.bSectorCountReg = 1;
    in.irDriveRegs.bSectorNumberReg = 1;
    in.irDriveRegs.bCylLowReg = 0x4F;
    in.irDriveRegs.bCylHighReg = 0xC2;
    in.bDriveNumber = static_cast<BYTE>(driveNumber);

    unsigned char outBuffer[sizeof(SENDCMDOUTPARAMS) + 512] = {};
    DWORD returned = 0;
    if (::DeviceIoControl(handle, SMART_RCV_DRIVE_DATA, &in, sizeof(in),
                          outBuffer, sizeof(outBuffer), &returned, nullptr)
        == FALSE) {
        if (error != nullptr) {
            *error = win32Reason("SATA SMART", ::GetLastError());
        }
        return false;
    }
    return true;
}

core::Metric<double> temperatureMetric(const NvmeSmartLog &log)
{
    const auto celsius = celsiusFromKelvin(log.compositeKelvin);
    if (!celsius.has_value()) {
        return core::Metric<double>::unavailable(
            QStringLiteral("SMART temperature out of range: %1 K").arg(log.compositeKelvin));
    }
    auto metric = core::Metric<double>::available(*celsius);
    metric.detail = QStringLiteral("NVMe SMART (critical warning 0x%1)")
                        .arg(log.criticalWarning, 2, 16, QLatin1Char('0'));
    return metric;
}

core::DiskHealth healthFromLog(const NvmeSmartLog &log)
{
    core::DiskHealth health;
    health.state = healthStateFromCriticalWarning(log.criticalWarning);
    health.rawCriticalWarning = log.criticalWarning;
    health.percentageUsed = log.percentageUsed;
    health.detail = QStringLiteral("NVMe critical warning 0x%1, used %2%")
                        .arg(log.criticalWarning, 2, 16, QLatin1Char('0'))
                        .arg(log.percentageUsed);
    return health;
}

QString formatTime(qint64 epochMs)
{
    if (epochMs <= 0) {
        return QStringLiteral("--:--:--");
    }
    return QDateTime::fromMSecsSinceEpoch(epochMs).toString(QStringLiteral("HH:mm:ss"));
}

} // namespace

struct StorageProvider::Impl {
    std::vector<DiskStatic> disks;
    std::vector<DiskRuntime> runtime;
    detail::PdhQuery pdh;
    std::map<int, PDH_HCOUNTER> readCounters;
    std::map<int, PDH_HCOUNTER> writeCounters;
    bool pdhReady = false;
    bool pdhPrimed = false;
};

StorageProvider::StorageProvider()
    : m_impl(std::make_unique<Impl>())
{
}

StorageProvider::~StorageProvider()
{
    for (const auto &runtime : m_impl->runtime) {
        if (runtime.handle != INVALID_HANDLE_VALUE) {
            ::CloseHandle(runtime.handle);
        }
    }
}

QString StorageProvider::name() const
{
    return QStringLiteral("win32");
}

bool StorageProvider::initialize(QString *error)
{
    for (int index = 0; index < 32; ++index) {
        wchar_t path[64];
        swprintf(path, 64, L"\\\\.\\PhysicalDrive%d", index);

        HANDLE handle = ::CreateFileW(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                      OPEN_EXISTING, 0, nullptr);
        if (handle == INVALID_HANDLE_VALUE) {
            continue;
        }

        DiskStatic disk;
        disk.index = index;

        STORAGE_PROPERTY_QUERY query{};
        query.PropertyId = StorageDeviceProperty;
        query.QueryType = PropertyStandardQuery;

        std::vector<unsigned char> buffer(1024, 0);
        DWORD returned = 0;
        if (::DeviceIoControl(handle, IOCTL_STORAGE_QUERY_PROPERTY, &query, sizeof(query),
                              buffer.data(), static_cast<DWORD>(buffer.size()), &returned, nullptr)
            != FALSE) {
            const auto *descriptor = reinterpret_cast<const STORAGE_DEVICE_DESCRIPTOR *>(buffer.data());
            if (descriptor->ProductIdOffset != 0) {
                disk.model = QString::fromLatin1(
                    reinterpret_cast<const char *>(buffer.data() + descriptor->ProductIdOffset)).trimmed();
            }
            disk.busType = static_cast<int>(descriptor->BusType);
            disk.busTypeName = busTypeName(disk.busType);
        }

        STORAGE_PROPERTY_QUERY seekQuery{};
        seekQuery.PropertyId = StorageDeviceSeekPenaltyProperty;
        seekQuery.QueryType = PropertyStandardQuery;

        DEVICE_SEEK_PENALTY_DESCRIPTOR seekDescriptor{};
        if (::DeviceIoControl(handle, IOCTL_STORAGE_QUERY_PROPERTY, &seekQuery, sizeof(seekQuery),
                              &seekDescriptor, sizeof(seekDescriptor), &returned, nullptr)
            != FALSE) {
            disk.media = seekDescriptor.IncursSeekPenalty ? core::MediaKind::Hdd : core::MediaKind::Ssd;
        }

        GET_LENGTH_INFORMATION length{};
        if (::DeviceIoControl(handle, IOCTL_DISK_GET_LENGTH_INFO, nullptr, 0, &length,
                              sizeof(length), &returned, nullptr)
            != FALSE) {
            disk.totalBytes = static_cast<quint64>(length.Length.QuadPart);
        } else {
            DISK_GEOMETRY_EX geometry{};
            if (::DeviceIoControl(handle, IOCTL_DISK_GET_DRIVE_GEOMETRY_EX, nullptr, 0, &geometry,
                                  sizeof(geometry), &returned, nullptr)
                != FALSE) {
                disk.totalBytes = static_cast<quint64>(geometry.DiskSize.QuadPart);
            }
        }

        m_impl->disks.push_back(std::move(disk));

        DiskRuntime runtime;
        runtime.handle = handle;   // 保持打开，供 SMART 查询复用
        m_impl->runtime.push_back(std::move(runtime));
    }

    if (m_impl->disks.empty()) {
        if (error != nullptr) {
            *error = QStringLiteral("no physical disk found");
        }
        return false;
    }

    if (m_impl->pdh.open(error)) {
        const QStringList instances = detail::enumeratePdhInstances(QStringLiteral("PhysicalDisk"));
        for (const QString &instance : instances) {
            const auto index = diskIndexFromPhysicalDiskInstance(instance);
            if (!index.has_value()) {
                continue;
            }
            PDH_HCOUNTER readCounter = nullptr;
            PDH_HCOUNTER writeCounter = nullptr;
            if (m_impl->pdh.addCounter(
                    QStringLiteral("\\PhysicalDisk(%1)\\Disk Read Bytes/sec").arg(instance),
                    &readCounter, nullptr)
                && m_impl->pdh.addCounter(
                    QStringLiteral("\\PhysicalDisk(%1)\\Disk Write Bytes/sec").arg(instance),
                    &writeCounter, nullptr)) {
                m_impl->readCounters[*index] = readCounter;
                m_impl->writeCounters[*index] = writeCounter;
            }
        }
        m_impl->pdhReady = !m_impl->readCounters.empty();
    }

    return true;
}

void StorageProvider::sample(std::vector<core::PhysicalDiskInfo> &disks,
                             std::vector<core::VolumeInfo> &volumes)
{
    disks.clear();
    volumes.clear();

    bool pdhCollected = false;
    if (m_impl->pdhReady) {
        QString pdhError;
        pdhCollected = m_impl->pdh.collect(&pdhError);
        if (pdhCollected) {
            if (!m_impl->pdhPrimed) {
                m_impl->pdhPrimed = true;
                pdhCollected = false;
            }
        }
    }

    const qint64 now = QDateTime::currentMSecsSinceEpoch();

    for (size_t i = 0; i < m_impl->disks.size(); ++i) {
        const auto &disk = m_impl->disks[i];
        auto &runtime = m_impl->runtime[i];

        core::PhysicalDiskInfo info;
        info.index = disk.index;
        info.model = disk.model;
        info.busType = disk.busTypeName;
        info.media = disk.media;
        info.totalBytes = disk.totalBytes;

        // ---- 温度 / 健康：按周期节流 ----
        const bool temperatureDue =
            runtime.lastTemperatureAttemptMs == 0 || (now - runtime.lastTemperatureAttemptMs) >= kTemperatureIntervalMs;
        const bool healthDue =
            runtime.lastHealthAttemptMs == 0 || (now - runtime.lastHealthAttemptMs) >= kHealthIntervalMs;

        if (temperatureDue || healthDue) {
            QString smartError;
            if (disk.busType == BusTypeNvme) {
                NvmeSmartLog log;
                const bool ok = queryNvmeSmart(runtime.handle, &log, &smartError);
                if (temperatureDue) {
                    runtime.lastTemperatureAttemptMs = now;
                    if (ok) {
                        runtime.temperature = temperatureMetric(log);
                        runtime.temperatureAtMs = now;
                    } else {
                        runtime.temperature = core::Metric<double>::unavailable(smartError);
                        runtime.temperatureAtMs = 0;
                    }
                }
                if (healthDue) {
                    runtime.lastHealthAttemptMs = now;
                    if (ok) {
                        runtime.health = healthFromLog(log);
                        runtime.healthAtMs = now;
                    } else {
                        runtime.health = core::DiskHealth{};
                        runtime.health.detail = smartError;
                        runtime.healthAtMs = 0;
                    }
                }
            } else {
                // SATA / 其它：尝试 ATA SMART；失败按原因降级
                const bool ok = querySataSmart(runtime.handle, disk.index, &smartError);
                if (temperatureDue) {
                    runtime.lastTemperatureAttemptMs = now;
                    runtime.temperature = core::Metric<double>::unavailable(
                        ok ? QStringLiteral("SATA SMART is not parsed yet") : smartError);
                    runtime.temperatureAtMs = 0;
                }
                if (healthDue) {
                    runtime.lastHealthAttemptMs = now;
                    runtime.health = core::DiskHealth{};
                    runtime.health.detail = ok ? QStringLiteral("SATA SMART is not parsed yet") : smartError;
                    runtime.healthAtMs = 0;
                }
            }
        }

        info.temperatureC = runtime.temperature;
        info.temperatureSampledAtMs = runtime.temperatureAtMs;
        if (!temperatureDue && info.temperatureC.status == core::DataStatus::Available) {
            // 本轮未重新采样 → Stale，保留上次值与真实采样时间
            info.temperatureC.status = core::DataStatus::Stale;
            info.temperatureC.detail = QStringLiteral("Throttled (4s) | last sampled %1")
                                           .arg(formatTime(runtime.temperatureAtMs));
        }

        info.health = runtime.health;
        info.healthSampledAtMs = runtime.healthAtMs;

        if (pdhCollected) {
            const auto readIt = m_impl->readCounters.find(disk.index);
            const auto writeIt = m_impl->writeCounters.find(disk.index);
            double readRate = 0.0;
            double writeRate = 0.0;
            if (readIt != m_impl->readCounters.end()
                && m_impl->pdh.doubleValue(readIt->second, &readRate, nullptr)) {
                info.readBytesPerSec = core::Metric<double>::available(readRate);
            }
            if (writeIt != m_impl->writeCounters.end()
                && m_impl->pdh.doubleValue(writeIt->second, &writeRate, nullptr)) {
                info.writeBytesPerSec = core::Metric<double>::available(writeRate);
            }
        }

        disks.push_back(std::move(info));
    }

    const DWORD mask = ::GetLogicalDrives();
    for (int letter = 0; letter < 26; ++letter) {
        if ((mask & (1u << letter)) == 0) {
            continue;
        }

        wchar_t root[4] = {static_cast<wchar_t>(L'A' + letter), L':', L'\\', L'\0'};

        core::VolumeInfo volume;
        volume.mountPoint = QString::fromWCharArray(root);

        wchar_t label[MAX_PATH] = {};
        if (::GetVolumeInformationW(root, label, MAX_PATH, nullptr, nullptr, nullptr, nullptr, 0) != FALSE) {
            volume.label = QString::fromWCharArray(label).trimmed();
        }

        ULARGE_INTEGER freeForCaller{};
        ULARGE_INTEGER totalBytes{};
        ULARGE_INTEGER totalFree{};
        if (::GetDiskFreeSpaceExW(root, &freeForCaller, &totalBytes, &totalFree) != FALSE) {
            volume.totalBytes = static_cast<quint64>(totalBytes.QuadPart);
            volume.freeBytes = static_cast<quint64>(totalFree.QuadPart);
        }

        wchar_t volumePath[16];
        swprintf(volumePath, 16, L"\\\\.\\%c:", static_cast<wchar_t>(L'A' + letter));
        HANDLE volumeHandle = ::CreateFileW(volumePath, 0, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                            nullptr, OPEN_EXISTING, 0, nullptr);
        if (volumeHandle != INVALID_HANDLE_VALUE) {
            std::vector<unsigned char> extentBuffer(sizeof(VOLUME_DISK_EXTENTS) + sizeof(DISK_EXTENT) * 8, 0);
            DWORD returned = 0;
            if (::DeviceIoControl(volumeHandle, IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, nullptr, 0,
                                  extentBuffer.data(), static_cast<DWORD>(extentBuffer.size()),
                                  &returned, nullptr)
                != FALSE) {
                const auto *extents = reinterpret_cast<const VOLUME_DISK_EXTENTS *>(extentBuffer.data());
                for (DWORD i = 0; i < extents->NumberOfDiskExtents; ++i) {
                    volume.diskIndices.push_back(static_cast<int>(extents->Extents[i].DiskNumber));
                }
            }
            ::CloseHandle(volumeHandle);
        }

        volumes.push_back(std::move(volume));
    }
}

} // namespace pulse::platform
