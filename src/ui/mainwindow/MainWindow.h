#pragma once

#include <optional>
#include <vector>

#include <QMainWindow>

#include "core/model/SystemSnapshot.h"
#include "ui/NavId.h"

class QStackedWidget;
class QCloseEvent;

namespace pulse::ui {

class CpuPage;
class MemoryPage;
class OverviewPage;

class SideNav;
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
    void setHistory(const std::vector<std::optional<double>> &cpuUsage,
                    const std::vector<std::optional<double>> &memoryUsage,
                    const std::vector<std::optional<double>> &networkRx = {},
                    const std::vector<std::optional<double>> &networkTx = {});

    /// 启用托盘模式后，关闭按钮改为隐藏主窗口。
    void setTrayModeEnabled(bool enabled);

signals:
    /// 主窗口因托盘模式被隐藏（用于首次提示）。
    void hiddenToTray();

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void buildUi();

    TopBar *m_topBar = nullptr;
    SideNav *m_sideNav = nullptr;
    QStackedWidget *m_stack = nullptr;
    class OverviewPage *m_overview = nullptr;
    class CpuPage *m_cpuPage = nullptr;
    class MemoryPage *m_memoryPage = nullptr;
    class NetworkPage *m_networkPage = nullptr;
    bool m_trayModeEnabled = false;
};

} // namespace pulse::ui
