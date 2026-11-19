#pragma once

#include <QWidget>

#include "core/model/HistorySnapshot.h"
#include "core/model/SystemSnapshot.h"

namespace pulse::ui {

/// 页面契约：接收一份快照即可刷新自身。页面不持有数据源。
class Page : public QWidget
{
    Q_OBJECT

public:
    explicit Page(QWidget *parent = nullptr)
        : QWidget(parent)
    {
    }

    virtual void setSnapshot(const core::SystemSnapshot &snapshot) = 0;

    /// F1：历史曲线数据。默认空实现，只有需要画曲线的页面覆写。
    virtual void applyHistory(const core::HistorySnapshot &history)
    {
        Q_UNUSED(history);
    }

    /// 设置页的「默认时间范围」：只影响曲线的窗口，不触发采集。
    virtual void setChartRangeSeconds(int seconds)
    {
        Q_UNUSED(seconds);
    }
};

} // namespace pulse::ui
