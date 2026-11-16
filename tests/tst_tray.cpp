#include <QtTest>

#include <QDateTime>
#include <QAction>
#include <QLabel>
#include <QMenu>
#include <QSignalSpy>
#include <QTimer>

#include <limits>

#include "core/model/SystemSnapshot.h"
#include "ui/mainwindow/MainWindow.h"
#include "ui/tray/TemperaturePopup.h"
#include "ui/tray/TrayController.h"

class TestTray : public QObject
{
    Q_OBJECT

private slots:
    void availableTemperaturesUseSnapshotAndPrimaryGpu();
    void unavailableTemperaturesNeverRenderAsZero();
    void nonFiniteTemperatureRendersUnavailable();
    void staleTemperaturesAreMarked();
    void freshnessExpiresWhilePopupRemainsOpen();
    void futureSnapshotTimestampIsNotShownAsRealtime();
    void oldSnapshotIsMarkedStale();
    void missingGpuRendersUnavailable();
    void popupDoesNotAcceptFocus();
    void hoverPollingIsSeparateFromFreshnessRefresh();
    void closingMainWindowHidesWhenTrayModeIsEnabled();
    void trayMenuTogglesTemperatureCardAndOpensWindow();
    void trayMenuRequestsRealExit();
    void popupPositionRespectsMonitorAndTaskbarBounds();
    void popupFallsBackWhenTrayGeometryIsInvalid();
};

void TestTray::availableTemperaturesUseSnapshotAndPrimaryGpu()
{
    pulse::core::SystemSnapshot snapshot;
    snapshot.timestampMs = QDateTime::currentMSecsSinceEpoch();
    snapshot.cpu.temperatureC = pulse::core::Metric<double>::available(47.5);

    pulse::core::GpuInfo secondary;
    secondary.temperatureC = pulse::core::Metric<double>::available(39.0);
    pulse::core::GpuInfo primary;
    primary.isPrimary = true;
    primary.temperatureC = pulse::core::Metric<double>::available(68.0);
    snapshot.gpus = {secondary, primary};

    pulse::ui::TemperaturePopup popup;
    popup.setSnapshot(snapshot);

    auto *cpuValue = popup.findChild<QLabel *>(QStringLiteral("cpuTemperatureValue"));
    auto *gpuValue = popup.findChild<QLabel *>(QStringLiteral("gpuTemperatureValue"));
    auto *cpuStatus = popup.findChild<QLabel *>(QStringLiteral("cpuTemperatureStatus"));
    QVERIFY(cpuValue != nullptr);
    QVERIFY(gpuValue != nullptr);
    QVERIFY(cpuStatus != nullptr);
    QCOMPARE(cpuValue->text(), QStringLiteral("48 ℃"));
    QCOMPARE(gpuValue->text(), QStringLiteral("68 ℃"));
    QCOMPARE(cpuStatus->text(), QStringLiteral("实时"));
}

void TestTray::unavailableTemperaturesNeverRenderAsZero()
{
    pulse::core::SystemSnapshot snapshot;
    snapshot.timestampMs = QDateTime::currentMSecsSinceEpoch();
    snapshot.cpu.temperatureC = pulse::core::Metric<double>::unavailable(QStringLiteral("sensor missing"));
    pulse::core::GpuInfo gpu;
    gpu.isPrimary = true;
    gpu.temperatureC = pulse::core::Metric<double>::unavailable(QStringLiteral("sensor missing"));
    snapshot.gpus.push_back(gpu);

    pulse::ui::TemperaturePopup popup;
    popup.setSnapshot(snapshot);

    auto *cpuValue = popup.findChild<QLabel *>(QStringLiteral("cpuTemperatureValue"));
    auto *gpuValue = popup.findChild<QLabel *>(QStringLiteral("gpuTemperatureValue"));
    QVERIFY(cpuValue != nullptr);
    QVERIFY(gpuValue != nullptr);
    QCOMPARE(cpuValue->text(), QStringLiteral("N/A"));
    QCOMPARE(gpuValue->text(), QStringLiteral("N/A"));
}

void TestTray::nonFiniteTemperatureRendersUnavailable()
{
    pulse::core::SystemSnapshot snapshot;
    snapshot.timestampMs = QDateTime::currentMSecsSinceEpoch();
    snapshot.cpu.temperatureC = pulse::core::Metric<double>::available(
        std::numeric_limits<double>::quiet_NaN());

    pulse::ui::TemperaturePopup popup;
    popup.setSnapshot(snapshot);

    auto *cpuValue = popup.findChild<QLabel *>(QStringLiteral("cpuTemperatureValue"));
    QVERIFY(cpuValue != nullptr);
    QCOMPARE(cpuValue->text(), QStringLiteral("N/A"));
    QCOMPARE(cpuValue->toolTip(), QStringLiteral("温度数据无效"));
}

void TestTray::staleTemperaturesAreMarked()
{
    pulse::core::SystemSnapshot snapshot;
    snapshot.timestampMs = QDateTime::currentMSecsSinceEpoch();
    snapshot.cpu.temperatureC = pulse::core::Metric<double>::available(51.0);
    snapshot.cpu.temperatureC.status = pulse::core::DataStatus::Stale;

    pulse::ui::TemperaturePopup popup;
    popup.setSnapshot(snapshot);

    auto *cpuValue = popup.findChild<QLabel *>(QStringLiteral("cpuTemperatureValue"));
    auto *cpuStatus = popup.findChild<QLabel *>(QStringLiteral("cpuTemperatureStatus"));
    QVERIFY(cpuValue != nullptr);
    QVERIFY(cpuStatus != nullptr);
    QCOMPARE(cpuValue->text(), QStringLiteral("51 ℃"));
    QCOMPARE(cpuStatus->text(), QStringLiteral("已过期"));
}

void TestTray::freshnessExpiresWhilePopupRemainsOpen()
{
    pulse::core::SystemSnapshot snapshot;
    snapshot.timestampMs = QDateTime::currentMSecsSinceEpoch() - 2500;
    snapshot.cpu.temperatureC = pulse::core::Metric<double>::available(51.0);

    pulse::ui::TemperaturePopup popup;
    popup.setSnapshot(snapshot);
    auto *cpuStatus = popup.findChild<QLabel *>(QStringLiteral("cpuTemperatureStatus"));
    QVERIFY(cpuStatus != nullptr);
    QCOMPARE(cpuStatus->text(), QStringLiteral("实时"));

    popup.show();
    QTRY_COMPARE_WITH_TIMEOUT(cpuStatus->text(), QStringLiteral("已过期"), 2200);
}

void TestTray::futureSnapshotTimestampIsNotShownAsRealtime()
{
    pulse::core::SystemSnapshot snapshot;
    snapshot.timestampMs = QDateTime::currentMSecsSinceEpoch() + 10000;
    snapshot.cpu.temperatureC = pulse::core::Metric<double>::available(51.0);

    pulse::ui::TemperaturePopup popup;
    popup.setSnapshot(snapshot);

    auto *cpuStatus = popup.findChild<QLabel *>(QStringLiteral("cpuTemperatureStatus"));
    QVERIFY(cpuStatus != nullptr);
    QCOMPARE(cpuStatus->text(), QStringLiteral("已过期"));
}

void TestTray::oldSnapshotIsMarkedStale()
{
    pulse::core::SystemSnapshot snapshot;
    snapshot.timestampMs = QDateTime::currentMSecsSinceEpoch() - 4000;
    snapshot.cpu.temperatureC = pulse::core::Metric<double>::available(51.0);

    pulse::ui::TemperaturePopup popup;
    popup.setSnapshot(snapshot);

    auto *cpuStatus = popup.findChild<QLabel *>(QStringLiteral("cpuTemperatureStatus"));
    QVERIFY(cpuStatus != nullptr);
    QCOMPARE(cpuStatus->text(), QStringLiteral("已过期"));
}

void TestTray::missingGpuRendersUnavailable()
{
    pulse::core::SystemSnapshot snapshot;
    snapshot.timestampMs = QDateTime::currentMSecsSinceEpoch();

    pulse::ui::TemperaturePopup popup;
    popup.setSnapshot(snapshot);

    auto *gpuValue = popup.findChild<QLabel *>(QStringLiteral("gpuTemperatureValue"));
    QVERIFY(gpuValue != nullptr);
    QCOMPARE(gpuValue->text(), QStringLiteral("N/A"));
    QCOMPARE(gpuValue->toolTip(), QStringLiteral("未检测到 GPU"));
}

void TestTray::popupDoesNotAcceptFocus()
{
    pulse::ui::TemperaturePopup popup;

    QVERIFY(popup.testAttribute(Qt::WA_ShowWithoutActivating));
    QVERIFY(popup.windowFlags().testFlag(Qt::WindowDoesNotAcceptFocus));
    QVERIFY(popup.windowFlags().testFlag(Qt::WindowStaysOnTopHint));
    QVERIFY(popup.windowFlags().testFlag(Qt::FramelessWindowHint));
}

void TestTray::hoverPollingIsSeparateFromFreshnessRefresh()
{
    pulse::ui::MainWindow window;
    pulse::ui::TrayController controller(&window);
    pulse::ui::TemperaturePopup popup;

    auto *hoverTimer = controller.findChild<QTimer *>(QStringLiteral("trayHoverTimer"));
    auto *freshnessTimer = popup.findChild<QTimer *>(QStringLiteral("temperatureFreshnessTimer"));
    QVERIFY(hoverTimer != nullptr);
    QVERIFY(freshnessTimer != nullptr);
    QCOMPARE(hoverTimer->interval(), 100);
    QCOMPARE(freshnessTimer->interval(), 1000);
    QVERIFY(!freshnessTimer->isActive());
}

void TestTray::closingMainWindowHidesWhenTrayModeIsEnabled()
{
    pulse::ui::MainWindow window;
    window.setTrayModeEnabled(true);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QVERIFY(!window.close());
    QVERIFY(!window.isVisible());
}

void TestTray::trayMenuRequestsRealExit()
{
    pulse::ui::MainWindow window;
    pulse::ui::TrayController controller(&window);
    QSignalSpy exitSpy(&controller, &pulse::ui::TrayController::exitRequested);
    auto *exitAction = window.findChild<QAction *>(QStringLiteral("exitPulseAction"));
    QVERIFY(exitAction != nullptr);

    exitAction->trigger();

    QCOMPARE(exitSpy.count(), 1);
}

void TestTray::trayMenuTogglesTemperatureCardAndOpensWindow()
{
    pulse::ui::MainWindow window;
    pulse::ui::TrayController controller(&window);
    auto *toggleAction = window.findChild<QAction *>(QStringLiteral("toggleTemperatureAction"));
    auto *openAction = window.findChild<QAction *>(QStringLiteral("openPulseAction"));
    QVERIFY(toggleAction != nullptr);
    QVERIFY(openAction != nullptr);
    QVERIFY(toggleAction->isChecked());
    QCOMPARE(toggleAction->text(), QStringLiteral("隐藏温度卡片"));

    toggleAction->trigger();
    QVERIFY(!toggleAction->isChecked());
    QCOMPARE(toggleAction->text(), QStringLiteral("显示温度卡片"));

    window.hide();
    openAction->trigger();
    QVERIFY(window.isVisible());
}

void TestTray::popupPositionRespectsMonitorAndTaskbarBounds()
{
    const QSize popupSize(330, 150);
    const QRect bottomRightTray(1880, 1020, 24, 20);
    const QRect primaryAvailable(0, 0, 1920, 1040);
    const QPoint primaryPosition = pulse::ui::TrayController::popupPositionForScreen(
        bottomRightTray, popupSize, primaryAvailable);
    QVERIFY(QRect(primaryPosition, popupSize).intersects(primaryAvailable));
    QVERIFY(primaryAvailable.contains(QRect(primaryPosition, popupSize)));

    const QRect leftMonitorAvailable(-1920, 40, 1920, 1040);
    const QRect topTaskbarTray(1880, 10, 24, 20);
    const QPoint topTaskbarPosition = pulse::ui::TrayController::popupPositionForScreen(
        topTaskbarTray, popupSize, primaryAvailable.adjusted(0, 40, 0, 0));
    QVERIFY(primaryAvailable.adjusted(0, 40, 0, 0).contains(
        QRect(topTaskbarPosition, popupSize)));

    const QRect leftBottomTray(-35, 1010, 25, 24);
    const QPoint leftMonitorPosition = pulse::ui::TrayController::popupPositionForScreen(
        leftBottomTray, popupSize, leftMonitorAvailable);
    QVERIFY(leftMonitorAvailable.contains(QRect(leftMonitorPosition, popupSize)));
}

void TestTray::popupFallsBackWhenTrayGeometryIsInvalid()
{
    // 图标被折叠进溢出区时 geometry() 无效，仍必须在可用区域内给出位置
    const QSize popupSize(330, 150);
    const QRect available(0, 0, 1920, 1040);
    const QPoint position =
        pulse::ui::TrayController::popupPositionForScreen(QRect(), popupSize, available);

    QVERIFY2(available.contains(QRect(position, popupSize)), "兜底位置必须完整落在可用区域内");
    QVERIFY(position.x() > available.center().x());   // 右下角锚定
    QVERIFY(position.y() > available.center().y());
}

QTEST_MAIN(TestTray)
#include "tst_tray.moc"
