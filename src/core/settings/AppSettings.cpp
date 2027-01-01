#include "core/settings/AppSettings.h"

#include <QSettings>

namespace pulse::core {
namespace {

constexpr const char *kCloseToTray = "ui/closeToTray";
constexpr const char *kTaskbarMonitor = "taskbar/monitor";
constexpr const char *kShowCpu = "taskbar/showCpu";
constexpr const char *kShowGpu = "taskbar/showGpu";
constexpr const char *kShowMemory = "taskbar/showMemory";
constexpr const char *kShowVram = "taskbar/showVram";
constexpr const char *kSamplingInterval = "sampling/intervalMs";
constexpr const char *kChartRange = "chart/rangeSeconds";
constexpr const char *kAlertEnabled = "alert/temperatureEnabled";
constexpr const char *kAlertThreshold = "alert/temperatureC";
constexpr const char *kAlertCooldown = "alert/cooldownSeconds";
constexpr const char *kAlertNetwork = "alert/networkEnabled";
constexpr const char *kAlertWifiBand = "alert/wifiBandEnabled";
constexpr const char *kAlertDisk = "alert/diskEnabled";
constexpr const char *kAlertDiskPercent = "alert/diskFreePercent";
constexpr const char *kAlertCpu = "alert/cpuEnabled";
constexpr const char *kWindowGeometry = "window/geometry";

QSettings makeSettings()
{
    return QSettings(QStringLiteral("Pulse"), QStringLiteral("Pulse"));
}

} // namespace

AppSettings AppSettingsStore::load()
{
    QSettings settings = makeSettings();
    AppSettings out;
    out.closeToTray = settings.value(QLatin1String(kCloseToTray), out.closeToTray).toBool();
    out.taskbarMonitor = settings.value(QLatin1String(kTaskbarMonitor), out.taskbarMonitor).toBool();
    out.showCpu = settings.value(QLatin1String(kShowCpu), out.showCpu).toBool();
    out.showGpu = settings.value(QLatin1String(kShowGpu), out.showGpu).toBool();
    out.showMemory = settings.value(QLatin1String(kShowMemory), out.showMemory).toBool();
    out.showVram = settings.value(QLatin1String(kShowVram), out.showVram).toBool();
    out.samplingIntervalMs =
        settings.value(QLatin1String(kSamplingInterval), out.samplingIntervalMs).toInt();
    out.chartRangeSeconds =
        settings.value(QLatin1String(kChartRange), out.chartRangeSeconds).toInt();
    out.temperatureAlertEnabled =
        settings.value(QLatin1String(kAlertEnabled), out.temperatureAlertEnabled).toBool();
    out.temperatureThresholdC =
        settings.value(QLatin1String(kAlertThreshold), out.temperatureThresholdC).toDouble();
    out.alertCooldownSeconds =
        settings.value(QLatin1String(kAlertCooldown), out.alertCooldownSeconds).toInt();
    out.networkAlertEnabled =
        settings.value(QLatin1String(kAlertNetwork), out.networkAlertEnabled).toBool();
    out.wifiBandAlertEnabled =
        settings.value(QLatin1String(kAlertWifiBand), out.wifiBandAlertEnabled).toBool();
    out.diskAlertEnabled =
        settings.value(QLatin1String(kAlertDisk), out.diskAlertEnabled).toBool();
    out.diskAlertThresholdPercent =
        settings.value(QLatin1String(kAlertDiskPercent), out.diskAlertThresholdPercent).toDouble();
    out.cpuAlertEnabled = settings.value(QLatin1String(kAlertCpu), out.cpuAlertEnabled).toBool();

    // 防御：非法值回落到默认
    if (out.samplingIntervalMs < 500 || out.samplingIntervalMs > 5000) {
        out.samplingIntervalMs = 1000;
    }
    if (out.chartRangeSeconds != 60 && out.chartRangeSeconds != 180
        && out.chartRangeSeconds != 300) {
        out.chartRangeSeconds = 60;
    }
    if (out.temperatureThresholdC < 40.0 || out.temperatureThresholdC > 110.0) {
        out.temperatureThresholdC = 85.0;
    }
    if (out.alertCooldownSeconds < 10 || out.alertCooldownSeconds > 3600) {
        out.alertCooldownSeconds = 60;
    }
    if (out.diskAlertThresholdPercent < 1.0 || out.diskAlertThresholdPercent > 50.0) {
        out.diskAlertThresholdPercent = 10.0;
    }
    return out;
}

void AppSettingsStore::save(const AppSettings &settings)
{
    QSettings out = makeSettings();
    out.setValue(QLatin1String(kCloseToTray), settings.closeToTray);
    out.setValue(QLatin1String(kTaskbarMonitor), settings.taskbarMonitor);
    out.setValue(QLatin1String(kShowCpu), settings.showCpu);
    out.setValue(QLatin1String(kShowGpu), settings.showGpu);
    out.setValue(QLatin1String(kShowMemory), settings.showMemory);
    out.setValue(QLatin1String(kShowVram), settings.showVram);
    out.setValue(QLatin1String(kSamplingInterval), settings.samplingIntervalMs);
    out.setValue(QLatin1String(kChartRange), settings.chartRangeSeconds);
    out.setValue(QLatin1String(kAlertEnabled), settings.temperatureAlertEnabled);
    out.setValue(QLatin1String(kAlertThreshold), settings.temperatureThresholdC);
    out.setValue(QLatin1String(kAlertCooldown), settings.alertCooldownSeconds);
    out.setValue(QLatin1String(kAlertNetwork), settings.networkAlertEnabled);
    out.setValue(QLatin1String(kAlertWifiBand), settings.wifiBandAlertEnabled);
    out.setValue(QLatin1String(kAlertDisk), settings.diskAlertEnabled);
    out.setValue(QLatin1String(kAlertDiskPercent), settings.diskAlertThresholdPercent);
    out.setValue(QLatin1String(kAlertCpu), settings.cpuAlertEnabled);
}

void AppSettingsStore::reset()
{
    makeSettings().clear();
}

QString AppSettingsStore::storageLocation()
{
    return makeSettings().fileName();
}

QByteArray AppSettingsStore::loadWindowGeometry()
{
    return makeSettings().value(QLatin1String(kWindowGeometry)).toByteArray();
}

void AppSettingsStore::saveWindowGeometry(const QByteArray &geometry)
{
    QSettings out = makeSettings();
    if (geometry.isEmpty()) {
        out.remove(QLatin1String(kWindowGeometry));
    } else {
        out.setValue(QLatin1String(kWindowGeometry), geometry);
    }
}

} // namespace pulse::core
