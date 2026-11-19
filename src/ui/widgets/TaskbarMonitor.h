#pragma once

#include <QVector>
#include <QWidget>

#include "core/model/SystemSnapshot.h"

class QTimer;

namespace pulse::ui {

/// 任务栏悬浮监控条：无边框、透明、置顶、鼠标穿透，贴在任务栏上沿右侧。
class TaskbarMonitor final : public QWidget
{
    Q_OBJECT

public:
    enum class SegmentKind {
        Label,     ///< 字段名，次要色
        Primary,   ///< CPU / 内存 / VRAM 数值
        Accent,    ///< GPU 数值
        NetUp,     ///< 预留：上传速率
        NetDown,   ///< 预留：下载速率
    };

    struct Segment {
        QString text;
        SegmentKind kind = SegmentKind::Label;
    };

    struct DisplayOptions {
        bool cpu = true;
        bool gpu = true;
        bool memory = true;
        bool vram = true;
    };

    explicit TaskbarMonitor(QWidget *parent = nullptr);

    void setSnapshot(const core::SystemSnapshot &snapshot);
    void setDisplayOptions(const DisplayOptions &options);

    /// 显示/隐藏（托盘菜单 / 设置页控制）。关闭后定时器不再自动显示。
    void setActive(bool active);
    bool isActive() const { return m_active; }

    const DisplayOptions &displayOptions() const { return m_options; }

    /// 两行内容（纯函数，便于单测）。
    static QVector<QVector<Segment>> buildLines(const core::SystemSnapshot &snapshot);
    static QVector<QVector<Segment>> buildLines(const core::SystemSnapshot &snapshot,
                                                const DisplayOptions &options);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    void reposition();
    QRect taskbarRect() const;
    void rebuildLines();

    QVector<QVector<Segment>> m_lines;
    core::SystemSnapshot m_snapshot;
    bool m_hasSnapshot = false;
    DisplayOptions m_options;
    QTimer *m_positionTimer = nullptr;
    bool m_active = true;
};

} // namespace pulse::ui
