#pragma once

#include <memory>

#include <QObject>
#include <QRect>
#include <QSize>

#include "core/model/SystemSnapshot.h"

class QAction;
class QMenu;
class QSystemTrayIcon;
class QTimer;

namespace pulse::ui {

class MainWindow;
class TemperaturePopup;

/// 托盘交互与温度卡片生命周期管理；不参与硬件采集。
class TrayController final : public QObject
{
    Q_OBJECT

public:
    explicit TrayController(MainWindow *mainWindow, QObject *parent = nullptr);
    ~TrayController() override;

    bool isAvailable() const;
    void updateSnapshot(const core::SystemSnapshot &snapshot);
    static QPoint popupPositionForScreen(const QRect &trayRect, const QSize &popupSize,
                                         const QRect &availableGeometry);

signals:
    void exitRequested();
    void taskbarMonitorToggled(bool visible);

private slots:
    void checkHover();
    void showMainWindow();
    void requestExit();

private:
    void showTemperaturePopup();
    void toggleTemperaturePopup();
    void updatePopupPosition();
    bool cursorIsInsideTrayOrPopup() const;
    void setTemperaturePopupEnabled(bool enabled);
    void onHiddenToTray();
    void updateHoverTimerState();
    bool isTrayGeometryValid() const;

    MainWindow *m_mainWindow = nullptr;
    QSystemTrayIcon *m_trayIcon = nullptr;
    QMenu *m_menu = nullptr;
    QAction *m_temperatureAction = nullptr;
    QTimer *m_hoverTimer = nullptr;
    QTimer *m_hideTimer = nullptr;
    std::unique_ptr<TemperaturePopup> m_popup;
    bool m_available = false;
    bool m_popupEnabled = true;
    bool m_balloonShown = false;
    bool m_menuOpen = false;   // 右键菜单打开期间暂停悬停检测
};

} // namespace pulse::ui
