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

QIcon makeTrayIcon()
{
    QPixmap pixmap(32, 32);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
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
    return QIcon(pixmap);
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
    m_menu->addSeparator();
    QAction *exitAction = m_menu->addAction(tr("退出 Pulse"));
    exitAction->setObjectName(QStringLiteral("exitPulseAction"));

    connect(openAction, &QAction::triggered, this, &TrayController::showMainWindow);
    connect(m_temperatureAction, &QAction::toggled,
            this, &TrayController::setTemperaturePopupEnabled);
    connect(exitAction, &QAction::triggered, this, &TrayController::requestExit);

    m_hoverTimer = new QTimer(this);
    m_hoverTimer->setObjectName(QStringLiteral("trayHoverTimer"));
    m_hoverTimer->setInterval(100);
    connect(m_hoverTimer, &QTimer::timeout, this, &TrayController::checkHover);

    m_hideTimer = new QTimer(this);
    m_hideTimer->setObjectName(QStringLiteral("trayHideTimer"));
    m_hideTimer->setSingleShot(true);
    m_hideTimer->setInterval(400);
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
                    if (reason == QSystemTrayIcon::Trigger
                        || reason == QSystemTrayIcon::DoubleClick) {
                        showMainWindow();
                    }
                });
        m_trayIcon->show();
        m_hoverTimer->start();
    }

    if (m_mainWindow != nullptr) {
        m_mainWindow->setTrayModeEnabled(m_available);
    }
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
    if (!m_available || !m_popupEnabled) {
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
    m_hoverTimer->stop();
    m_hideTimer->stop();
    m_popup->hide();
    if (m_trayIcon != nullptr) {
        m_trayIcon->hide();
    }
    emit exitRequested();
}

void TrayController::showTemperaturePopup()
{
    if (!m_available || m_trayIcon == nullptr || !m_popupEnabled) {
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
}

} // namespace pulse::ui
