#pragma once

#include <QWidget>

class QLabel;
class QTimer;

namespace pulse::ui {

/// 顶部状态栏（56px）：品牌 / 主机信息 / DEMO 徽标 / 时钟。
class TopBar : public QWidget
{
    Q_OBJECT

public:
    explicit TopBar(QWidget *parent = nullptr);

private:
    QLabel *m_clock = nullptr;
    QTimer *m_clockTimer = nullptr;
};

} // namespace pulse::ui
