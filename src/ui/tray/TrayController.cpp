#include "ui/tray/TrayController.h"

#include <QAction>
#include <QApplication>
#include <QIcon>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QSystemTrayIcon>

#include "ui/mainwindow/MainWindow.h"
#include "ui/theme/Theme.h"

namespace pulse::ui {
namespace {

/// 按目标像素尺寸矢量重绘（以 32×32 为逻辑坐标），保证各 DPI 下清晰。
QPixmap renderTrayPixmap(int size)
{
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(static_cast<double>(size) / 32.0, static_cast<double>(size) / 32.0);

    const auto &colors = theme::colors();
    painter.setPen(Qt::NoPen);
    painter.setBrush(colors.surface);
    painter.drawRoundedRect(QRectF(2, 2, 28, 28), 7, 7);
    painter.setPen(QPen(colors.primary, 2.2, Qt::SolidLine,
                        Qt::RoundCap, Qt::RoundJoin));
    QPainterPath pulse;
    pulse.moveTo(7, 17);
    pulse.lineTo(11, 17);
    pulse.lineTo(14, 10);
    pulse.lineTo(18, 22);
    pulse.lineTo(21, 15);
    pulse.lineTo(25, 15);
    painter.drawPath(pulse);
    return pixmap;
}

QIcon makeTrayIcon()
{
    QIcon icon;
    // 16/20/24/32/40/48/64：覆盖 100% / 125% / 150% / 200% 缩放与任务栏/溢出区尺寸
    for (int size : {16, 20, 24, 32, 40, 48, 64}) {
        icon.addPixmap(renderTrayPixmap(size));
    }
    return icon;
}

} // namespace

TrayController::TrayController(MainWindow *mainWindow, QObject *parent)
    : QObject(parent)
    , m_mainWindow(mainWindow)
    , m_available(QSystemTrayIcon::isSystemTrayAvailable())
{
    QApplication::setQuitOnLastWindowClosed(!m_available);

    m_menu = new QMenu(m_mainWindow);
    m_menu->setObjectName(QStringLiteral("trayMenu"));

    QAction *openAction = m_menu->addAction(tr("打开 Pulse"));
    openAction->setObjectName(QStringLiteral("openPulseAction"));

    m_taskbarAction = m_menu->addAction(tr("任务栏监控"));
    m_taskbarAction->setObjectName(QStringLiteral("toggleTaskbarMonitorAction"));
    m_taskbarAction->setCheckable(true);
    m_taskbarAction->setChecked(true);

    m_menu->addSeparator();

    QAction *exitAction = m_menu->addAction(tr("退出 Pulse"));
    exitAction->setObjectName(QStringLiteral("exitPulseAction"));

    connect(openAction, &QAction::triggered, this, &TrayController::showMainWindow);
    connect(exitAction, &QAction::triggered, this, &TrayController::requestExit);
    connect(m_taskbarAction, &QAction::toggled, this, &TrayController::taskbarMonitorToggled);

    if (m_available) {
        m_trayIcon = new QSystemTrayIcon(makeTrayIcon(), this);
        m_trayIcon->setToolTip(tr("Pulse"));
        m_trayIcon->setContextMenu(m_menu);
        connect(m_trayIcon, &QSystemTrayIcon::activated, this,
                [this](QSystemTrayIcon::ActivationReason reason) {
                    if (reason == QSystemTrayIcon::Trigger
                        || reason == QSystemTrayIcon::DoubleClick) {
                        showMainWindow();
                    }
                });
        m_trayIcon->show();
    }

    if (m_mainWindow != nullptr) {
        m_mainWindow->setTrayModeEnabled(m_available);
        connect(m_mainWindow, &MainWindow::hiddenToTray, this, &TrayController::onHiddenToTray);
    }
}

TrayController::~TrayController()
{
    if (m_trayIcon != nullptr) {
        m_trayIcon->hide();
    }
    if (m_mainWindow != nullptr) {
        m_mainWindow->setTrayModeEnabled(false);
    }
}

bool TrayController::isAvailable() const
{
    return m_available;
}

void TrayController::updateSnapshot(const core::SystemSnapshot &snapshot)
{
    if (m_trayIcon == nullptr) {
        return;
    }

    QString cpu = QStringLiteral("N/A");
    if (snapshot.cpu.temperatureC.value.has_value()) {
        cpu = QString::number(*snapshot.cpu.temperatureC.value, 'f', 0) + QStringLiteral("°C");
    }

    QString gpu = QStringLiteral("N/A");
    for (const auto &info : snapshot.gpus) {
        if (info.temperatureC.value.has_value()) {
            gpu = QString::number(*info.temperatureC.value, 'f', 0) + QStringLiteral("°C");
            break;
        }
    }

    m_trayIcon->setToolTip(tr("Pulse · CPU %1 · GPU %2").arg(cpu, gpu));
}

void TrayController::onHiddenToTray()
{
    if (m_balloonShown || m_trayIcon == nullptr) {
        return;
    }
    m_balloonShown = true;
    m_trayIcon->showMessage(tr("Pulse 已最小化到托盘"),
                            tr("可在 Windows 任务栏设置中固定 Pulse 图标，方便查看状态。"),
                            QSystemTrayIcon::Information, 6000);
}

void TrayController::showMainWindow()
{
    if (m_mainWindow == nullptr) {
        return;
    }
    m_mainWindow->showNormal();
    m_mainWindow->raise();
    m_mainWindow->activateWindow();
}

void TrayController::requestExit()
{
    if (m_trayIcon != nullptr) {
        m_trayIcon->hide();
    }
    emit exitRequested();
}

} // namespace pulse::ui
