#pragma once

#include <QVector>
#include <QWidget>

class QTimer;

namespace pulse::core {
struct SystemSnapshot;
}

namespace pulse::ui {

/// 任务栏悬浮监控条：无边框、透明、置顶、鼠标穿透，贴在任务栏空白区（托盘左侧）。
/// 说明：Windows 11 已移除 DeskBand，无法真正嵌入任务栏；本控件是覆盖在任务栏上的窄窗口。
class TaskbarMonitor final : public QWidget
{
    Q_OBJECT

public:
    enum class SegmentKind {
        Label,     ///< 字段名，次要色
        Primary,   ///< CPU/VRAM 数值
        Accent,    ///< GPU 数值
        NetUp,     ///< 上传速率
        NetDown,   ///< 下载速率
    };

    struct Segment {
        QString text;
        SegmentKind kind = SegmentKind::Label;
    };

    explicit TaskbarMonitor(QWidget *parent = nullptr);

    void setSnapshot(const core::SystemSnapshot &snapshot);

    /// 显示/隐藏（托盘菜单控制）。关闭后定时器不再自动显示。
    void setActive(bool active);
    bool isActive() const { return m_active; }

    /// 两行内容（纯函数，便于单测）。
    static QVector<QVector<Segment>> buildLines(const core::SystemSnapshot &snapshot);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    void reposition();
    QRect taskbarRect() const;

    QVector<QVector<Segment>> m_lines;
    QTimer *m_positionTimer = nullptr;
    bool m_active = true;
};

} // namespace pulse::ui
