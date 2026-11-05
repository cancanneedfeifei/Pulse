#include "platform/win/MemoryProvider.h"

#include <windows.h>

#include "core/model/SystemSnapshot.h"

namespace pulse::platform {

bool MemoryProvider::initialize(QString *error)
{
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    if (::GlobalMemoryStatusEx(&status) == FALSE) {
        if (error != nullptr) {
            *error = QStringLiteral("GlobalMemoryStatusEx failed");
        }
        return false;
    }
    return true;
}

void MemoryProvider::sample(core::MemoryInfo &out)
{
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    if (::GlobalMemoryStatusEx(&status) == FALSE) {
        out.usedBytes = core::Metric<quint64>::unavailable(QStringLiteral("GlobalMemoryStatusEx failed"));
        out.availableBytes = core::Metric<quint64>::unavailable(QStringLiteral("GlobalMemoryStatusEx failed"));
        out.usagePercent = core::Metric<double>::unavailable(QStringLiteral("GlobalMemoryStatusEx failed"));
        return;
    }

    out.totalBytes = status.ullTotalPhys;
    out.availableBytes = core::Metric<quint64>::available(status.ullAvailPhys);

    const quint64 used = status.ullTotalPhys - status.ullAvailPhys;
    out.usedBytes = core::Metric<quint64>::available(used);

    if (status.ullTotalPhys > 0) {
        const double percent = static_cast<double>(used) / static_cast<double>(status.ullTotalPhys) * 100.0;
        out.usagePercent = core::Metric<double>::available(percent);
    } else {
        out.usagePercent = core::Metric<double>::unavailable(QStringLiteral("total memory reported as 0"));
    }

    // 提交量/缓存量需要额外计数器，Phase 2 不采集，保持 N/A。
    out.committedBytes = core::Metric<quint64>::unavailable(QStringLiteral("not collected in phase 2"));
    out.cachedBytes = core::Metric<quint64>::unavailable(QStringLiteral("not collected in phase 2"));
}

QString MemoryProvider::name() const
{
    return QStringLiteral("win32");
}

} // namespace pulse::platform