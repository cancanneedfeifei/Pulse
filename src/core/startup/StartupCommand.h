#pragma once

#include <QString>

namespace pulse::core {

/// 开机自启时附加的命令行参数：主程序据此静默启动到托盘。
inline constexpr char kAutoStartArgument[] = "--autostart";

/// 把可执行文件路径与附加参数组装成启动项命令行（路径始终加引号，避免空格被拆分）。
QString makeStartupCommand(const QString &executablePath,
                           const QString &arguments = QString());

/// 判断启动项命令行是否指向给定可执行文件（忽略大小写与附加参数）。
bool startupCommandLaunches(const QString &commandLine, const QString &executablePath);

} // namespace pulse::core
