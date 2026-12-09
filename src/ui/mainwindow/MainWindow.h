#pragma once

#include <optional>
#include <vector>

#include <QMainWindow>

#include "core/model/SystemSnapshot.h"
#include "core/model/HistorySnapshot.h"
#include "core/settings/AppSettings.h"
#include "ui/NavId.h"

class QStackedWidget;

namespace pulse::core {
class SpeedTestController;
class WifiSwitchController;
class DiagnosisController;
}

namespace pulse::ui {
class Page;
class SettingsPage;
} // namespace pulse::ui
class QCloseEvent;

namespace pulse::ui {

class CpuPage;
class MemoryPage;
class OverviewPage;

class SideNav;
class TaskbarMonitor;
class TopBar;

/// 主窗口：顶部栏 + 左侧导航 + 内容区（QStackedWidget）。
class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

    /// 切换页面；同时同步导航选中态。
    void showPage(NavId id);
    NavId currentPage() const;

    /// 把同一份快照下发给所有页面。
    void setSnapshot(const core::SystemSnapshot &snapshot);

    /// 历史序列（来自 SnapshotStore），用于详情页与 Overview 的曲线。
    /// F1：一份历史快照，分发到所有页面（各页自行决定画什么）。
    void setHistory(const core::HistorySnapshot &history);

    /// 任务栏监控条显隐（托盘菜单控制）
    void setTaskbarMonitorVisible(bool visible);

    /// 网络测速控制器（由装配点注入；为空时网络页入口按钮禁用）。
    void setSpeedTestController(core::SpeedTestController *controller);
    /// Wi-Fi 频段切换控制器（由装配点注入；为空时「切到 5 GHz」按钮禁用）。
    void setWifiSwitchController(core::WifiSwitchController *controller);

    /// 手动网络诊断控制器（由装配点注入；为空时「网络诊断」按钮禁用）。
    void setDiagnosisController(core::DiagnosisController *controller);

    /// 应用全局设置（任务栏显示项、关闭行为、图表范围）。
    void applyAppSettings(const core::AppSettings &settings);

    SettingsPage *settingsPage() const { return m_settingsPage; }

    /// 启用托盘模式后，关闭按钮改为隐藏主窗口。
    void setTrayModeEnabled(bool enabled);

signals:
    /// 主窗口因托盘模式被隐藏（用于首次提示）。
    void hiddenToTray();

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void buildUi();

    /// 当前可见页（页面都在 QScrollArea 里）。
    Page *visiblePage() const;

    /// 用最近一份快照/历史补刷当前页（切页时调用）。
    void refreshCurrentPage();

    TopBar *m_topBar = nullptr;
    SideNav *m_sideNav = nullptr;
    QStackedWidget *m_stack = nullptr;
    class OverviewPage *m_overview = nullptr;
    class CpuPage *m_cpuPage = nullptr;
    class MemoryPage *m_memoryPage = nullptr;
    class NetworkPage *m_networkPage = nullptr;
    std::vector<Page *> m_pages;   // F1：历史统一分发目标
    bool m_trayModeEnabled = false;
    bool m_closeToTray = true;
    TaskbarMonitor *m_taskbarMonitor = nullptr;
    SettingsPage *m_settingsPage = nullptr;

    // 隐藏页不刷新：缓存最近一份数据，切页时补刷
    core::SystemSnapshot m_lastSnapshot;
    core::HistorySnapshot m_lastHistory;
    bool m_hasSnapshot = false;
    bool m_hasHistory = false;
};

} // namespace pulse::ui
