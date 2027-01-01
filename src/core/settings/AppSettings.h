#pragma once

#include <QByteArray>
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

    // 其他系统提醒（与温度共用托盘气泡出口）
    bool networkAlertEnabled = true;            ///< 网络不可用 / 系统代理端口不通
    bool wifiBandAlertEnabled = true;           ///< Wi-Fi 连到了 2.4 GHz
    bool diskAlertEnabled = true;               ///< 磁盘剩余空间不足
    double diskAlertThresholdPercent = 10.0;    ///< 剩余百分比低于该值时提醒
    bool cpuAlertEnabled = true;                ///< CPU 持续高负载
};

/// 设置读写（QSettings，注册表/ini 由平台决定）。
class AppSettingsStore
{
public:
    static AppSettings load();
    static void save(const AppSettings &settings);
    static void reset();
    static QString storageLocation();

    /// 主窗口几何（QWidget::saveGeometry 的原始字节）；空表示从未保存过。
    static QByteArray loadWindowGeometry();
    static void saveWindowGeometry(const QByteArray &geometry);
};

} // namespace pulse::core
