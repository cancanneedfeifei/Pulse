#pragma once

#include <QWidget>

class QTimer;

namespace pulse::ui {

/// 16×16 的旋转弧线，表示「这一项正在检测」。
/// 只在诊断进行中显示，不参与布局尺寸计算（外层用固定列宽）。
class Spinner : public QWidget
{
public:
    explicit Spinner(QWidget *parent = nullptr);

    void start();
    void stop();
    bool isSpinning() const;

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    QTimer *m_timer = nullptr;
    int m_angle = 0;
};

} // namespace pulse::ui
