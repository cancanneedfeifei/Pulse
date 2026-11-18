#include "ui/tray/TrayController.h"

#include <QAction>
#include <QApplication>
#include <QCursor>
#include <QGuiApplication>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QSystemTrayIcon>
#include <QTimer>

#include "ui/mainwindow/MainWindow.h"
#include "ui/tray/TemperaturePopup.h"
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
    , m_popup(std::make_unique<TemperaturePopup>())
    , m_available(QSystemTrayIcon::isSystemTrayAvailable())
{
    QApplication::setQuitOnLastWindowClosed(!m_available);
    m_menu = new QMenu(m_mainWindow);
    m_menu->setObjectName(QStringLiteral("trayMenu"));
    QAction *openAction = m_menu->addAction(tr("打开 Pulse"));
    openAction->setObjectName(QStringLiteral("openPulseAction"));
    m_temperatureAction = m_menu->addAction(tr("显示温度卡片"));
    m_temperatureAction->setObjectName(QStringLiteral("toggleTemperatureAction"));
    m_temperatureAction->setCheckable(true);
    m_temperatureAction->setChecked(true);
    m_temperatureAction->setText(tr("隐藏温度卡片"));
    QAction *taskbarAction = m_menu->addAction(tr("任务栏监控"));
    taskbarAction->setObjectName(QStringLiteral("toggleTaskbarMonitorAction"));
    taskbarAction->setCheckable(true);
    taskbarAction->setChecked(true);
    m_menu->addSeparator();
    QAction *exitAction = m_menu->addAction(tr("退出 Pulse"));
    exitAction->setObjectName(QStringLiteral("exitPulseAction"));

    connect(openAction, &QAction::triggered, this, &TrayController::showMainWindow);
    connect(m_temperatureAction, &QAction::toggled,
            this, &TrayController::setTemperaturePopupEnabled);
    connect(exitAction, &QAction::triggered, this, &TrayController::requestExit);
    connect(taskbarAction, &QAction::toggled, this, &TrayController::taskbarMonitorToggled);

    // 菜单弹出期间暂停悬停检测并收起卡片，避免遮挡菜单
    connect(m_menu, &QMenu::aboutToShow, this, [this]() {
        m_menuOpen = true;
        m_hoverTimer->stop();
        m_hideTimer->stop();
        m_popup->hide();
    });
    connect(m_menu, &QMenu::aboutToHide, this, [this]() {
        m_menuOpen = false;
        updateHoverTimerState();
    });

    m_hoverTimer = new QTimer(this);
    m_hoverTimer->setObjectName(QStringLiteral("trayHoverTimer"));
    m_hoverTimer->setInterval(100);
    connect(m_hoverTimer, &QTimer::timeout, this, &TrayController::checkHover);

    m_hideTimer = new QTimer(this);
    m_hideTimer->setObjectName(QStringLiteral("trayHideTimer"));
    m_hideTimer->setSingleShot(true);
    m_hideTimer->setInterval(100);
    connect(m_hideTimer, &QTimer::timeout, this, [this]() {
        if (!cursorIsInsideTrayOrPopup()) {
            m_popup->hide();
        }
    });

    if (m_available) {
        m_trayIcon = new QSystemTrayIcon(makeTrayIcon(), this);
        m_trayIcon->setToolTip(tr("Pulse · CPU / GPU 温度"));
        m_trayIcon->setContextMenu(m_menu);
        connect(m_trayIcon, &QSystemTrayIcon::activated, this,
                [this](QSystemTrayIcon::ActivationReason reason) {
                    // 左键切换温度卡片（几何无效时也能触发）；双击打开主窗口
                    if (reason == QSystemTrayIcon::Trigger) {
                        toggleTemperaturePopup();
                    } else if (reason == QSystemTrayIcon::DoubleClick) {
                        showMainWindow();
                    }
                });
        m_trayIcon->show();
        m_hoverTimer->start();
    }

    if (m_mainWindow != nullptr) {
        m_mainWindow->setTrayModeEnabled(m_available);
        connect(m_mainWindow, &MainWindow::hiddenToTray, this, &TrayController::onHiddenToTray);
    }

    updateHoverTimerState();
}

void TrayController::onHiddenToTray()
{
    if (m_balloonShown || m_trayIcon == nullptr) {
        return;
    }
    m_balloonShown = true;
    m_trayIcon->showMessage(tr("Pulse 已最小化到托盘"),
                            tr("可在 Windows 任务栏设置中固定 Pulse 图标，方便查看温度。"),
                            QSystemTrayIcon::Information, 6000);
}

TrayController::~TrayController()
{
    m_hoverTimer->stop();
    m_hideTimer->stop();
    m_popup->hide();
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

QPoint TrayController::popupPositionForScreen(const QRect &trayRect, const QSize &popupSize,
                                              const QRect &availableGeometry)
{
    // 托盘几何无效（图标在溢出区/被隐藏）：退化为可用区域右下角
    if (!trayRect.isValid()) {
        int fallbackX = availableGeometry.right() - popupSize.width() - 11;
        int fallbackY = availableGeometry.bottom() - popupSize.height() - 11;
        fallbackX = qBound(availableGeometry.left(), fallbackX,
                           qMax(availableGeometry.left(), availableGeometry.right() - popupSize.width() + 1));
        fallbackY = qBound(availableGeometry.top(), fallbackY,
                           qMax(availableGeometry.top(), availableGeometry.bottom() - popupSize.height() + 1));
        return QPoint(fallbackX, fallbackY);
    }

    int x = trayRect.center().x() - popupSize.width() / 2;
    int y = trayRect.top() - popupSize.height() - 8;
    if (y < availableGeometry.top()) {
        y = trayRect.bottom() + 8;
    }
    x = qBound(availableGeometry.left(), x,
               qMax(availableGeometry.left(), availableGeometry.right() - popupSize.width() + 1));
    y = qBound(availableGeometry.top(), y,
               qMax(availableGeometry.top(), availableGeometry.bottom() - popupSize.height() + 1));
    return QPoint(x, y);
}

void TrayController::updateSnapshot(const core::SystemSnapshot &snapshot)
{
    m_popup->setSnapshot(snapshot);
}

void TrayController::checkHover()
{
    if (!m_available || !m_popupEnabled || m_menuOpen) {
        return;
    }

    const QRect trayRect = m_trayIcon->geometry();
    if (trayRect.isValid() && trayRect.contains(QCursor::pos())) {
        m_hideTimer->stop();
        showTemperaturePopup();
        return;
    }

    if (m_popup->isVisible() && m_popup->geometry().contains(QCursor::pos())) {
        m_hideTimer->stop();
        return;
    }

    if (m_popup->isVisible() && !m_hideTimer->isActive()) {
        m_hideTimer->start();
    }

    // 几何是否有效会变化（图标被折叠/展开），按需调整轮询频率
    updateHoverTimerState();
}

bool TrayController::isTrayGeometryValid() const
{
    return m_trayIcon != nullptr && m_trayIcon->geometry().isValid();
}

void TrayController::updateHoverTimerState()
{
    if (!m_available || m_trayIcon == nullptr || !m_popupEnabled || m_menuOpen) {
        m_hoverTimer->stop();
        return;
    }

    // 几何有效时 100 ms 精准响应；无效时降到 800 ms 仅探测图标是否重新可见
    const int interval = isTrayGeometryValid() ? 100 : 800;
    if (!m_hoverTimer->isActive()) {
        m_hoverTimer->setInterval(interval);
        m_hoverTimer->start();
    } else if (m_hoverTimer->interval() != interval) {
        m_hoverTimer->setInterval(interval);
    }
}

void TrayController::showMainWindow()
{
    // 恢复主窗口前先收起卡片，避免卡片残留遮挡
    m_hideTimer->stop();
    m_popup->hide();
    if (m_mainWindow == nullptr) {
        return;
    }
    m_mainWindow->showNormal();
    m_mainWindow->raise();
    m_mainWindow->activateWindow();
}

void TrayController::requestExit()
{
    m_hoverTimer->stop();
    m_hideTimer->stop();
    m_popup->hide();
    if (m_trayIcon != nullptr) {
        m_trayIcon->hide();
    }
    emit exitRequested();
}

void TrayController::toggleTemperaturePopup()
{
    if (m_popup->isVisible()) {
        m_hideTimer->stop();
        m_popup->hide();
        return;
    }
    showTemperaturePopup();
}

void TrayController::showTemperaturePopup()
{
    if (!m_available || m_trayIcon == nullptr || !m_popupEnabled || m_menuOpen) {
        return;
    }
    updatePopupPosition();
    if (!m_popup->isVisible()) {
        m_popup->show();
    }
}

void TrayController::updatePopupPosition()
{
    const QRect trayRect = m_trayIcon->geometry();
    if (!trayRect.isValid()) {
        m_popup->hide();
        return;
    }

    m_popup->adjustSize();
    const QSize popupSize = m_popup->sizeHint().expandedTo(m_popup->minimumSize());
    QScreen *screen = QGuiApplication::screenAt(trayRect.center());
    if (screen == nullptr) {
        screen = QGuiApplication::primaryScreen();
    }
    if (screen == nullptr) {
        m_popup->hide();
        return;
    }

    const QRect available = screen->availableGeometry();
    m_popup->move(popupPositionForScreen(trayRect, popupSize, available));
}

bool TrayController::cursorIsInsideTrayOrPopup() const
{
    const QPoint cursor = QCursor::pos();
    return (m_trayIcon != nullptr && m_trayIcon->geometry().contains(cursor))
           || (m_popup->isVisible() && m_popup->geometry().contains(cursor));
}

void TrayController::setTemperaturePopupEnabled(bool enabled)
{
    m_popupEnabled = enabled;
    m_temperatureAction->setText(enabled ? tr("隐藏温度卡片") : tr("显示温度卡片"));
    if (!enabled) {
        m_hideTimer->stop();
        m_popup->hide();
    }
    updateHoverTimerState();
}

} // namespace pulse::ui
