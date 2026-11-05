#pragma once

#include <QWidget>

class QLabel;

namespace pulse::ui {

/// 状态标记：圆点 + 文字。
class StatusPill : public QWidget
{
    Q_OBJECT

public:
    enum class State { Neutral, Active };

    explicit StatusPill(QWidget *parent = nullptr);

    void setState(State state, QString text);

    State state() const { return m_state; }
    QString text() const;

private:
    QLabel *m_dot = nullptr;
    QLabel *m_text = nullptr;
    State m_state = State::Neutral;
};

} // namespace pulse::ui
