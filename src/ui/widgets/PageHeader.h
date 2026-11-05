#pragma once

#include <QWidget>

class QHBoxLayout;
class QLabel;

namespace pulse::ui {

/// 页头：标题 + 副标题 + 右侧插槽。
class PageHeader : public QWidget
{
    Q_OBJECT

public:
    explicit PageHeader(QString title, QWidget *parent = nullptr);

    QString title() const;
    void setSubtitle(QString subtitle);
    void setTrailing(QWidget *widget);

private:
    QLabel *m_title = nullptr;
    QLabel *m_subtitle = nullptr;
    QHBoxLayout *m_layout = nullptr;
};

} // namespace pulse::ui
