#pragma once

#include <QObject>

class QAction;
class QMenu;
class QSystemTrayIcon;

namespace pulse::core {
struct SystemSnapshot;
}

namespace pulse::ui {

class MainWindow;

/// 托盘图标与右键菜单。悬停温度卡片已移除，实时数据改由任务栏监控条呈现。
class TrayController final : public QObject
{
    Q_OBJECT

public:
    explicit TrayController(MainWindow *mainWindow, QObject *parent = nullptr);
    ~TrayController() override;

    bool isAvailable() const;

    /// 更新托盘提示文本（不做任何硬件访问）。
    void updateSnapshot(const core::SystemSnapshot &snapshot);

    /// 高温报警气泡。
    void showAlert(const QString &title, const QString &body);

    /// 与设置页同步「任务栏监控」勾选状态。
    void setTaskbarMonitorChecked(bool visible);

signals:
    void exitRequested();
    void taskbarMonitorToggled(bool visible);

private slots:
    void showMainWindow();
    void requestExit();
    void onHiddenToTray();

private:
    MainWindow *m_mainWindow = nullptr;
    QMenu *m_menu = nullptr;
    QSystemTrayIcon *m_trayIcon = nullptr;
    QAction *m_taskbarAction = nullptr;
    bool m_available = false;
    bool m_balloonShown = false;
};

} // namespace pulse::ui
