#include "platform/win/PdhQuery.h"

namespace pulse::platform::detail {
namespace {

QString pdhError(const char *what, PDH_STATUS status)
{
    return QStringLiteral("%1 failed (0x%2)")
        .arg(QString::fromLatin1(what), QString::number(static_cast<quint32>(status), 16));
}

} // namespace

PdhQuery::~PdhQuery()
{
    if (m_query != nullptr) {
        ::PdhCloseQuery(m_query);
        m_query = nullptr;
    }
}

bool PdhQuery::open(QString *error)
{
    const PDH_STATUS status = ::PdhOpenQueryW(nullptr, 0, &m_query);
    if (status != ERROR_SUCCESS) {
        if (error != nullptr) {
            *error = pdhError("PdhOpenQuery", status);
        }
        m_query = nullptr;
        return false;
    }
    return true;
}

bool PdhQuery::addCounter(const QString &englishPath, PDH_HCOUNTER *out, QString *error)
{
    if (m_query == nullptr) {
        if (error != nullptr) {
            *error = QStringLiteral("query not open");
        }
        return false;
    }

    PDH_HCOUNTER counter = nullptr;
    const PDH_STATUS status =
        ::PdhAddEnglishCounterW(m_query, reinterpret_cast<LPCWSTR>(englishPath.utf16()), 0, &counter);
    if (status != ERROR_SUCCESS) {
        if (error != nullptr) {
            *error = QStringLiteral("%1: %2")
                         .arg(pdhError("PdhAddEnglishCounter", status), englishPath);
        }
        return false;
    }

    if (out != nullptr) {
        *out = counter;
    }
    return true;
}

bool PdhQuery::collect(QString *error)
{
    if (m_query == nullptr) {
        if (error != nullptr) {
            *error = QStringLiteral("query not open");
        }
        return false;
    }

    const PDH_STATUS status = ::PdhCollectQueryData(m_query);
    if (status != ERROR_SUCCESS) {
        if (error != nullptr) {
            *error = pdhError("PdhCollectQueryData", status);
        }
        return false;
    }
    return true;
}

bool PdhQuery::doubleValue(PDH_HCOUNTER counter, double *out, QString *error) const
{
    if (counter == nullptr) {
        if (error != nullptr) {
            *error = QStringLiteral("counter not added");
        }
        return false;
    }

    PDH_FMT_COUNTERVALUE value{};
    const PDH_STATUS status =
        ::PdhGetFormattedCounterValue(counter, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, nullptr, &value);
    if (status != ERROR_SUCCESS) {
        if (error != nullptr) {
            *error = pdhError("PdhGetFormattedCounterValue", status);
        }
        return false;
    }
    if (value.CStatus != PDH_CSTATUS_VALID_DATA && value.CStatus != PDH_CSTATUS_NEW_DATA) {
        if (error != nullptr) {
            *error = QStringLiteral("counter status 0x%1")
                         .arg(QString::number(static_cast<quint32>(value.CStatus), 16));
        }
        return false;
    }

    if (out != nullptr) {
        *out = value.doubleValue;
    }
    return true;
}

} // namespace pulse::platform::detail