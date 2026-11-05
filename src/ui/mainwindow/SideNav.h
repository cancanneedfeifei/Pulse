#pragma once

#include <QVector>
#include <QWidget>

#include "ui/NavId.h"

class QButtonGroup;
class QPushButton;

namespace pulse::ui {

/// 左侧导航（220px）。顺序固定，单选。
class SideNav : public QWidget
{
    Q_OBJECT

public:
    explicit SideNav(QWidget *parent = nullptr);

    int count() const;
    QPushButton *buttonAt(int index) const;

    void setCurrent(NavId id);
    NavId current() const;

signals:
    void navRequested(pulse::ui::NavId id);

private:
    QButtonGroup *m_group = nullptr;
    QVector<QPushButton *> m_buttons;
};

} // namespace pulse::ui
