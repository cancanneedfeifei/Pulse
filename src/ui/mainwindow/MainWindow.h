#pragma once

#include <QMainWindow>

namespace pulse::ui {

/// Phase 1A 的最小主窗口：仅用于验证 Qt Widgets 与构建链路。
/// 顶部栏 / 侧边导航 / 页面在 Phase 1B 加入（AGENTS.md §8.1）。
class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
};

} // namespace pulse::ui
