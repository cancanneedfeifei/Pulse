#include <memory>

#include <QApplication>
#include <QIcon>
#include <QDir>
#include <QLockFile>
#include <QMessageBox>
#include <QStandardPaths>

#include "app/MonitorService.h"
#include "core/store/SnapshotStore.h"
#include "hardware/NvmlBackend.h"
#include "platform/win/CpuProvider.h"
#include "platform/win/GpuProvider.h"
#include "platform/win/NetworkProvider.h"
#include "platform/win/PowerProvider.h"
#include "platform/win/StorageProvider.h"
#include "platform/win/MemoryProvider.h"
#include "ui/mainwindow/MainWindow.h"
#include "ui/tray/TrayController.h"
#include "ui/theme/Theme.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Pulse"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    app.setStyleSheet(pulse::ui::theme::loadStyleSheet());

    // 单实例保护：托盘应用重复启动会产生多个图标与多条采样线程
    const QString lockPath =
        QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
            .filePath(QStringLiteral("pulse-single-instance.lock"));
    QLockFile instanceLock(lockPath);
    instanceLock.setStaleLockTime(0);
    if (!instanceLock.tryLock(100)) {
        QMessageBox duplicateBox(QMessageBox::Information, QStringLiteral("Pulse"),
                                 QStringLiteral("Pulse 已在运行，请查看系统托盘。"),
                                 QMessageBox::Ok);
        duplicateBox.setObjectName(QStringLiteral("duplicateInstanceBox"));
        duplicateBox.exec();
        return 0;
    }

    app.setWindowIcon(QIcon(QStringLiteral(":/icons/pulse-256.png")));

    pulse::ui::MainWindow window;
    pulse::ui::TrayController trayController(&window);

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
    QObject::connect(store, &pulse::core::SnapshotStore::snapshotAppended, &window,
                     [&window, &trayController, store](const pulse::core::SystemSnapshot &snapshot) {
                         window.setSnapshot(snapshot);
                         window.setHistory(store->historySnapshot());
                         trayController.updateSnapshot(snapshot);
                     });
    QObject::connect(&app, &QCoreApplication::aboutToQuit,
                     service, &pulse::app::MonitorService::stop);
    QObject::connect(&trayController, &pulse::ui::TrayController::exitRequested,
                     &app, &QCoreApplication::quit);
    QObject::connect(&trayController, &pulse::ui::TrayController::taskbarMonitorToggled,
                     &window, &pulse::ui::MainWindow::setTaskbarMonitorVisible);

    window.show();
    service->start();

    return QApplication::exec();
}
