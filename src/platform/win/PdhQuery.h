#pragma once

// 内部实现头：仅 pulse_platform 的 .cpp 可包含，不属于对外接口。

#include <windows.h>

#include <pdh.h>
#include <pdhmsg.h>

#include <QString>
#include <QStringList>

namespace pulse::platform::detail {

/// PDH 查询的 RAII 封装。所有计数器必须用英文路径（PdhAddEnglishCounterW）。
class PdhQuery
{
public:
    PdhQuery() = default;
    ~PdhQuery();

    PdhQuery(const PdhQuery &) = delete;
    PdhQuery &operator=(const PdhQuery &) = delete;

    bool open(QString *error);
    bool addCounter(const QString &englishPath, PDH_HCOUNTER *out, QString *error);
    void removeCounter(PDH_HCOUNTER counter);
    bool collect(QString *error);
    bool doubleValue(PDH_HCOUNTER counter, double *out, QString *error) const;

private:
    PDH_HQUERY m_query = nullptr;
};

/// 枚举某个 PDH 对象的全部实例名（如 "GPU Engine"）。
QStringList enumeratePdhInstances(const QString &objectName);

} // namespace pulse::platform::detail