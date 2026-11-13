#include "platform/win/StorageProvider.h"

#include <windows.h>
#include <winioctl.h>

#include <map>
#include <utility>

#include "platform/win/PdhQuery.h"
#include "platform/win/StorageParsing.h"

namespace pulse::platform {
namespace {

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

struct DiskStatic {
    int index = 0;
    QString model;
    QString busType;
    core::MediaKind media = core::MediaKind::Unknown;
    quint64 totalBytes = 0;
};

} // namespace

struct StorageProvider::Impl {
    std::vector<DiskStatic> disks;
    detail::PdhQuery pdh;
    std::map<int, PDH_HCOUNTER> readCounters;   // diskIndex -> counter
    std::map<int, PDH_HCOUNTER> writeCounters;
    bool pdhReady = false;
    bool pdhPrimed = false;
    QString pdhError;
};

StorageProvider::StorageProvider()
    : m_impl(std::make_unique<Impl>())
{
}

StorageProvider::~StorageProvider() = default;

QString StorageProvider::name() const
{
    return QStringLiteral("win32");
}

bool StorageProvider::initialize(QString *error)
{
    // 1) 枚举物理盘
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
            disk.busType = busTypeName(static_cast<int>(descriptor->BusType));
        }

        // 介质类型：SeekPenalty（1=HDD，0=SSD）
        STORAGE_PROPERTY_QUERY seekQuery{};
        seekQuery.PropertyId = StorageDeviceSeekPenaltyProperty;
        seekQuery.QueryType = PropertyStandardQuery;

        DEVICE_SEEK_PENALTY_DESCRIPTOR seekDescriptor{};
        if (::DeviceIoControl(handle, IOCTL_STORAGE_QUERY_PROPERTY, &seekQuery, sizeof(seekQuery),
                              &seekDescriptor, sizeof(seekDescriptor), &returned, nullptr)
            != FALSE) {
            disk.media = seekDescriptor.IncursSeekPenalty ? core::MediaKind::Hdd : core::MediaKind::Ssd;
        }

        // 容量：0 权限句柄上 LENGTH_INFO 可能被拒，回退到 GEOMETRY_EX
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
        ::CloseHandle(handle);
    }

    if (m_impl->disks.empty()) {
        if (error != nullptr) {
            *error = QStringLiteral("no physical disk found");
        }
        return false;
    }

    // 2) PDH 读写速度：实例名以盘号开头
    if (m_impl->pdh.open(&m_impl->pdhError)) {
        const QStringList instances = detail::enumeratePdhInstances(QStringLiteral("PhysicalDisk"));
        for (const QString &instance : instances) {
            const auto index = diskIndexFromPhysicalDiskInstance(instance);
            if (!index.has_value()) {
                continue;
            }
            PDH_HCOUNTER readCounter = nullptr;
            PDH_HCOUNTER writeCounter = nullptr;
            const QString readPath =
                QStringLiteral("\\PhysicalDisk(%1)\\Disk Read Bytes/sec").arg(instance);
            const QString writePath =
                QStringLiteral("\\PhysicalDisk(%1)\\Disk Write Bytes/sec").arg(instance);

            if (m_impl->pdh.addCounter(readPath, &readCounter, nullptr)
                && m_impl->pdh.addCounter(writePath, &writeCounter, nullptr)) {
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

    // 物理盘：静态信息来自 initialize，速度来自 PDH
    bool pdhCollected = false;
    if (m_impl->pdhReady) {
        QString pdhError;
        pdhCollected = m_impl->pdh.collect(&pdhError);
        if (pdhCollected) {
            if (!m_impl->pdhPrimed) {
                m_impl->pdhPrimed = true;   // 首帧只建立基线
                pdhCollected = false;
            }
        }
    }

    for (const auto &disk : m_impl->disks) {
        core::PhysicalDiskInfo info;
        info.index = disk.index;
        info.model = disk.model;
        info.busType = disk.busType;
        info.media = disk.media;
        info.totalBytes = disk.totalBytes;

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

    // 逻辑卷：盘符 → 容量 + 归属盘号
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

        // 归属物理盘：卷 → 磁盘区间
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