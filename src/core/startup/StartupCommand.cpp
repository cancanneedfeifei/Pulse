#include "core/startup/StartupCommand.h"

#include <QDir>

namespace pulse::core {
namespace {

QString normalizePath(const QString &path)
{
    return QDir::cleanPath(QDir::fromNativeSeparators(path.trimmed()));
}

/// Windows 命令行首个可执行文件：带引号取引号内，否则取第一个空白前的部分。
QString commandExecutable(const QString &commandLine)
{
    const QString trimmed = commandLine.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }
    if (trimmed.startsWith(QLatin1Char('"'))) {
        const qsizetype end = trimmed.indexOf(QLatin1Char('"'), 1);
        return end < 0 ? QString() : trimmed.mid(1, end - 1);
    }
    qsizetype end = 0;
    while (end < trimmed.size() && !trimmed.at(end).isSpace()) {
        ++end;
    }
    return trimmed.left(end);
}

} // namespace

QString makeStartupCommand(const QString &executablePath, const QString &arguments)
{
    QString command = QStringLiteral("\"%1\"").arg(QDir::toNativeSeparators(executablePath));
    const QString suffix = arguments.trimmed();
    if (!suffix.isEmpty()) {
        command += QLatin1Char(' ');
        command += suffix;
    }
    return command;
}

bool startupCommandLaunches(const QString &commandLine, const QString &executablePath)
{
    const QString wanted = normalizePath(executablePath);
    if (wanted.isEmpty()) {
        return false;
    }
    const QString registered = commandExecutable(commandLine);
    if (registered.isEmpty()) {
        return false;
    }
    return normalizePath(registered).compare(wanted, Qt::CaseInsensitive) == 0;
}

} // namespace pulse::core
