#include <memory>

#include <QApplication>

#include "app/MonitorService.h"
#include "core/store/SnapshotStore.h"
#include "platform/win/CpuProvider.h"
#include "platform/win/MemoryProvider.h"
#include "ui/mainwindow/MainWindow.h"
#include "ui/theme/Theme.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Pulse"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    app.setStyleSheet(pulse::ui::theme::loadStyleSheet());

    pulse::ui::MainWindow window;

    auto *store = new pulse::core::SnapshotStore(pulse::core::SnapshotStore::kDefaultCapacity, &app);
    auto *service = new pulse::app::MonitorService(
        std::make_unique<pulse::platform::CpuProvider>(),
        std::make_unique<pulse::platform::MemoryProvider>(), &app);

    QObject::connect(service, &pulse::app::MonitorService::snapshotReady,
                     store, &pulse::core::SnapshotStore::append);
    QObject::connect(store, &pulse::core::SnapshotStore::snapshotAppended, &window,
                     [&window, store](const pulse::core::SystemSnapshot &snapshot) {
                         window.setSnapshot(snapshot);
                         window.setHistory(store->cpuUsageSeries(), store->memoryUsageSeries());
                     });
    QObject::connect(&app, &QCoreApplication::aboutToQuit,
                     service, &pulse::app::MonitorService::stop);

    window.show();
    service->start();

    return QApplication::exec();
}