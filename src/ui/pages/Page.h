#pragma once

#include <QWidget>

namespace pulse::core {
struct SystemSnapshot;
}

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
};

} // namespace pulse::ui
