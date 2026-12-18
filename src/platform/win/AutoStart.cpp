#include "platform/win/AutoStart.h"

#include <windows.h>

#include <string>
#include <utility>

#include <QCoreApplication>
#include <QVector>

#include "core/startup/StartupCommand.h"

namespace pulse::platform {
namespace {

constexpr const wchar_t *kDefaultRunKey =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr const wchar_t *kValueName = L"Pulse";

QString systemErrorText(LONG status)
{
    wchar_t *buffer = nullptr;
    const DWORD length = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, static_cast<DWORD>(status), 0, reinterpret_cast<LPWSTR>(&buffer), 0, nullptr);
    QString text;
    if (length > 0 && buffer != nullptr) {
        text = QString::fromWCharArray(buffer, static_cast<int>(length)).trimmed();
    }
    if (buffer != nullptr) {
        LocalFree(buffer);
    }
    if (text.isEmpty()) {
        return QStringLiteral("Windows 错误 %1").arg(status);
    }
    return QStringLiteral("%1（错误码 %2）").arg(text).arg(status);
}

void setError(QString *error, LONG status)
{
    if (error != nullptr) {
        *error = systemErrorText(status);
    }
}

} // namespace

AutoStart::AutoStart()
    : AutoStart(QString::fromWCharArray(kDefaultRunKey))
{
}

AutoStart::AutoStart(QString runKey)
    : m_runKey(std::move(runKey))
{
}

bool AutoStart::isEnabled() const
{
    const std::wstring runKey = m_runKey.toStdWString();
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, runKey.c_str(), 0, KEY_QUERY_VALUE, &key)
        != ERROR_SUCCESS) {
        return false;
    }

    DWORD type = 0;
    DWORD bytes = 0;
    LONG status = RegQueryValueExW(key, kValueName, nullptr, &type, nullptr, &bytes);
    if (status != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ)
        || bytes < sizeof(wchar_t)) {
        RegCloseKey(key);
        return false;
    }

    // 多分配一个字符，保证未以 NUL 结尾的畸形值也能安全读取
    QVector<wchar_t> buffer(static_cast<qsizetype>(bytes / sizeof(wchar_t)) + 1, L'\0');
    DWORD size = static_cast<DWORD>(buffer.size() * sizeof(wchar_t));
    status = RegQueryValueExW(key, kValueName, nullptr, &type,
                              reinterpret_cast<LPBYTE>(buffer.data()), &size);
    RegCloseKey(key);
    if (status != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ)) {
        return false;
    }

    const QString command = QString::fromWCharArray(buffer.constData());
    return core::startupCommandLaunches(command, QCoreApplication::applicationFilePath());
}

bool AutoStart::setEnabled(bool enabled, QString *error)
{
    if (error != nullptr) {
        error->clear();
    }
    const std::wstring runKey = m_runKey.toStdWString();

    if (!enabled) {
        HKEY key = nullptr;
        const LONG openStatus =
            RegOpenKeyExW(HKEY_CURRENT_USER, runKey.c_str(), 0, KEY_SET_VALUE, &key);
        if (openStatus == ERROR_FILE_NOT_FOUND) {
            return true;
        }
        if (openStatus != ERROR_SUCCESS) {
            setError(error, openStatus);
            return false;
        }
        const LONG deleteStatus = RegDeleteValueW(key, kValueName);
        RegCloseKey(key);
        if (deleteStatus == ERROR_SUCCESS || deleteStatus == ERROR_FILE_NOT_FOUND) {
            return true;
        }
        setError(error, deleteStatus);
        return false;
    }

    HKEY key = nullptr;
    LONG status = RegCreateKeyExW(HKEY_CURRENT_USER, runKey.c_str(), 0, nullptr,
                                  REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, nullptr, &key, nullptr);
    if (status != ERROR_SUCCESS) {
        setError(error, status);
        return false;
    }

    const QString command =
        core::makeStartupCommand(QCoreApplication::applicationFilePath(),
                                 QString::fromLatin1(core::kAutoStartArgument));
    const std::wstring data = command.toStdWString();
    status = RegSetValueExW(key, kValueName, 0, REG_SZ,
                            reinterpret_cast<const BYTE *>(data.c_str()),
                            static_cast<DWORD>((data.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(key);
    if (status != ERROR_SUCCESS) {
        setError(error, status);
        return false;
    }
    return true;
}

} // namespace pulse::platform
