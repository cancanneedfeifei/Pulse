#include <memory>

#include <QApplication>
#include <QIcon>
#include <QDir>
#include <QLockFile>
#include <QMessageBox>
#include <QStandardPaths>

#include "app/ConnectivityService.h"
#include "app/MonitorService.h"
#include "app/SpeedTestService.h"
#include "app/WifiSwitchService.h"
#include "app/DiagnosisService.h"
#include "core/alerts/AlertEngine.h"
#include "core/settings/AppSettings.h"
#include "core/startup/StartupCommand.h"
#include "core/store/SnapshotStore.h"
#include "hardware/NvmlBackend.h"
#include "platform/win/AutoStart.h"
#include "platform/win/CpuProvider.h"
#include "platform/win/GpuProvider.h"
#include "platform/win/NetworkProvider.h"
#include "platform/win/PowerProvider.h"
#include "platform/win/StorageProvider.h"
#include "platform/win/MemoryProvider.h"
#include "platform/win/SpeedTestRunner.h"
#include "ui/mainwindow/MainWindow.h"
#include "ui/pages/SettingsPage.h"
#include "ui/tray/TrayController.h"
#include "ui/theme/Theme.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Pulse"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    // 由登录启动项触发时带这个参数：静默到托盘，重复启动也不弹提示框
    const bool autoStarted =
        QCoreApplication::arguments().contains(QString::fromLatin1(pulse::core::kAutoStartArgument));

    app.setStyleSheet(pulse::ui::theme::loadStyleSheet());

    // 单实例保护：托盘应用重复启动会产生多个图标与多条采样线程
    const QString lockPath =
        QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
            .filePath(QStringLiteral("pulse-single-instance.lock"));
    QLockFile instanceLock(lockPath);
    instanceLock.setStaleLockTime(0);
    if (!instanceLock.tryLock(100)) {
        if (!autoStarted) {
            QMessageBox duplicateBox(QMessageBox::Information, QStringLiteral("Pulse"),
                                     QStringLiteral("Pulse 已在运行，请查看系统托盘。"),
                                     QMessageBox::Ok);
            duplicateBox.setObjectName(QStringLiteral("duplicateInstanceBox"));
            duplicateBox.exec();
        }
        return 0;
    }

    app.setWindowIcon(QIcon(QStringLiteral(":/icons/pulse-256.png")));

    pulse::ui::MainWindow window;
    pulse::ui::TrayController trayController(&window);

    // 开机自启：注册表读写只在 platform，界面只发意图；装配点负责失败回滚与提示
    pulse::platform::AutoStart autoStart;
    if (auto *page = window.settingsPage()) {
        page->setAutoStartEnabled(autoStart.isEnabled());
        QObject::connect(page, &pulse::ui::SettingsPage::autoStartRequested, &window,
                         [&window, &autoStart](bool enabled) {
                             QString error;
                             const bool ok = autoStart.setEnabled(enabled, &error);
                             if (auto *settingsPage = window.settingsPage()) {
                                 settingsPage->setAutoStartEnabled(autoStart.isEnabled());
                             }
                             if (!ok) {
                                 QMessageBox::warning(&window, QStringLiteral("Pulse"),
                                                      QStringLiteral("无法更新开机自启：%1").arg(error));
                             }
                         });
    }

    // 网络测速：接口在 core，WinHTTP 实现在 platform，线程与信号桥接在 app
    auto *speedTest =
        new pulse::app::SpeedTestService(std::make_unique<pulse::platform::SpeedTestRunner>(), &app);
    window.setSpeedTestController(speedTest);

    // Wi-Fi 频段切换：wlanapi 实现在 platform，阻塞调用放进 app 的工作线程
    auto *wifiSwitch = new pulse::app::WifiSwitchService(&app);
    window.setWifiSwitchController(wifiSwitch);

    // 手动网络诊断：六项探测全部阻塞，跑在独立线程，可取消
    auto *diagnosis = new pulse::app::DiagnosisService(&app);
    window.setDiagnosisController(diagnosis);

    auto *store = new pulse::core::SnapshotStore(pulse::core::SnapshotStore::kDefaultCapacity, &app);
    // 厂商后端是可选的：没有 NVIDIA 驱动时 initialize() 失败，GPU 通用能力照常
    std::vector<std::unique_ptr<pulse::core::IGpuSensorBackend>> gpuBackends;
    gpuBackends.push_back(std::make_unique<pulse::hardware::NvmlBackend>());
    auto *service = new pulse::app::MonitorService(
        std::make_unique<pulse::platform::CpuProvider>(),
        std::make_unique<pulse::platform::MemoryProvider>(),
        std::make_unique<pulse::platform::GpuProvider>(std::move(gpuBackends)),
        std::make_unique<pulse::platform::StorageProvider>(),
        std::make_unique<pulse::platform::NetworkProvider>(),
        std::make_unique<pulse::platform::PowerProvider>(), &app);

    QObject::connect(service, &pulse::app::MonitorService::snapshotReady,
                     store, &pulse::core::SnapshotStore::append);

    // 连接状态探测：注册表读取 + 代理端口 TCP 测试都在独立线程（10 s 一次）
    auto *connectivity = new pulse::app::ConnectivityService(&app);
    QObject::connect(connectivity, &pulse::app::ConnectivityService::updated,
                     service, &pulse::app::MonitorService::setConnectivityInfo);
    connectivity->start();

    // F3：设置与告警（温度 / 网络 / Wi-Fi 频段 / 磁盘 / CPU 持续高负载）
    pulse::core::AlertEngine alertEngine;
    const pulse::core::AppSettings initialSettings = pulse::core::AppSettingsStore::load();
    auto alertConfig = [](const pulse::core::AppSettings &settings) {
        pulse::core::AlertEngine::Config config;
        config.temperatureEnabled = settings.temperatureAlertEnabled;
        config.temperatureThresholdC = settings.temperatureThresholdC;
        config.temperatureCooldownSeconds = settings.alertCooldownSeconds;
        config.networkEnabled = settings.networkAlertEnabled;
        config.wifiBandEnabled = settings.wifiBandAlertEnabled;
        config.diskEnabled = settings.diskAlertEnabled;
        config.diskFreePercent = settings.diskAlertThresholdPercent;
        config.cpuSustainedEnabled = settings.cpuAlertEnabled;
        return config;
    };
    alertEngine.configure(alertConfig(initialSettings));
    window.applyAppSettings(initialSettings);
    service->setIntervalMs(initialSettings.samplingIntervalMs);
    if (auto *settingsPage = window.settingsPage()) {
        settingsPage->applySettings(initialSettings);
        QObject::connect(settingsPage, &pulse::ui::SettingsPage::settingsChanged, &window,
                         [&window, service, &alertEngine, alertConfig](const pulse::core::AppSettings &updated) {
                             pulse::core::AppSettingsStore::save(updated);
                             window.applyAppSettings(updated);
                             service->setIntervalMs(updated.samplingIntervalMs);
                             alertEngine.configure(alertConfig(updated));
                         });
    }
    QObject::connect(&trayController, &pulse::ui::TrayController::taskbarMonitorToggled, &window,
                     [&window, &trayController](bool visible) {
                         if (auto *page = window.settingsPage()) {
                             auto updated = page->settings();
                             updated.taskbarMonitor = visible;
                             page->applySettings(updated);
                             pulse::core::AppSettingsStore::save(updated);
                         }
                         window.setTaskbarMonitorVisible(visible);
                     });
    QObject::connect(store, &pulse::core::SnapshotStore::snapshotAppended, &window,
                     [&window, &trayController, store, &alertEngine](const pulse::core::SystemSnapshot &snapshot) {
                         window.setSnapshot(snapshot);
                         window.setHistory(store->historySnapshot());
                         trayController.updateSnapshot(snapshot);

                         for (const auto &alert : alertEngine.check(snapshot, snapshot.timestampMs)) {
                             trayController.showAlert(alert.title, alert.body);
                         }
                     });
    QObject::connect(&app, &QCoreApplication::aboutToQuit,
                     service, &pulse::app::MonitorService::stop);
    QObject::connect(&trayController, &pulse::ui::TrayController::exitRequested,
                     &app, &QCoreApplication::quit);


    // 开机自启时静默进托盘；托盘不可用则仍显示主窗口，避免用户找不到入口
    if (!autoStarted || !trayController.isAvailable()) {
        window.show();
    }
    service->start();

    return QApplication::exec();
}
