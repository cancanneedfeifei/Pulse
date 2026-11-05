#pragma once

#include <QWidget>

class QLabel;
class QVBoxLayout;

namespace pulse::ui {

/// 带标题的面板：surface 底 + 1px 边框。
class SectionPanel : public QWidget
{
    Q_OBJECT

public:
    explicit SectionPanel(QString title, QWidget *parent = nullptr);

    void setContent(QWidget *content);

private:
    QLabel *m_title = nullptr;
    QVBoxLayout *m_body = nullptr;
};

} // namespace pulse::ui
