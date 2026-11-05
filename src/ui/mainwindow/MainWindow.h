#pragma once

#include <QMainWindow>

#include "core/model/SystemSnapshot.h"
#include "ui/NavId.h"

class QStackedWidget;

namespace pulse::ui {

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

private:
    void buildUi();

    TopBar *m_topBar = nullptr;
    SideNav *m_sideNav = nullptr;
    QStackedWidget *m_stack = nullptr;
};

} // namespace pulse::ui
