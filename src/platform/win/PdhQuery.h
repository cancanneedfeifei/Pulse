#pragma once

// 内部实现头：仅 pulse_platform 的 .cpp 可包含，不属于对外接口。

#include <windows.h>

#include <pdh.h>
#include <pdhmsg.h>

#include <QString>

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

    /// 采样一次；PDH 的比率型计数器需要两次采样才有值。
    bool collect(QString *error);

    /// 读取格式化后的 double 值（PDH_FMT_NOCAP100，不做 100 封顶）。
    bool doubleValue(PDH_HCOUNTER counter, double *out, QString *error) const;

private:
    PDH_HQUERY m_query = nullptr;
};

} // namespace pulse::platform::detail