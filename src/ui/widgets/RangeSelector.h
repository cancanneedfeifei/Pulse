#pragma once

#include <QWidget>

class QButtonGroup;

namespace pulse::ui {

/// 时间范围选择器：1 / 3 / 5 分钟。
class RangeSelector : public QWidget
{
    Q_OBJECT

public:
    explicit RangeSelector(QWidget *parent = nullptr);

    int rangeSeconds() const { return m_rangeSeconds; }
    void setRangeSeconds(int seconds);

signals:
    void rangeChanged(int seconds);

private:
    QButtonGroup *m_group = nullptr;
    int m_rangeSeconds = 60;
};

} // namespace pulse::ui