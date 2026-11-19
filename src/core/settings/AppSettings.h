#pragma once

#include <QString>

namespace pulse::core {

/// 全局用户设置。纯数据，不依赖 Qt Widgets；持久化见 AppSettingsStore。
struct AppSettings {
    // 主界面
    bool closeToTray = true;          ///< 关闭主窗口时最小化到托盘（否则退出）

    // 任务栏监控条
    bool taskbarMonitor = true;
    bool showCpu = true;
    bool showGpu = true;
    bool showMemory = true;
    bool showVram = true;

    // 采样与图表
    int samplingIntervalMs = 1000;
    int chartRangeSeconds = 60;

    // 温度告警
    bool temperatureAlertEnabled = true;
    double temperatureThresholdC = 85.0;
    int alertCooldownSeconds = 60;
};

/// 设置读写（QSettings，注册表/ini 由平台决定）。
class AppSettingsStore
{
public:
    static AppSettings load();
    static void save(const AppSettings &settings);
    static void reset();
    static QString storageLocation();
};

} // namespace pulse::core
