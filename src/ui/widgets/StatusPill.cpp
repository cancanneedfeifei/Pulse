#include "ui/widgets/StatusPill.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QStyle>

namespace pulse::ui {

StatusPill::StatusPill(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);

    m_dot = new QLabel(QStringLiteral("●"), this);
    m_dot->setObjectName(QStringLiteral("statusDot"));
    layout->addWidget(m_dot);

    m_text = new QLabel(QStringLiteral("N/A"), this);
    m_text->setObjectName(QStringLiteral("statusText"));
    layout->addWidget(m_text);
}

void StatusPill::setState(State state, QString text)
{
    m_state = state;
    m_dot->setProperty("active", state == State::Active);
    m_text->setText(text);
    m_dot->style()->unpolish(m_dot);
    m_dot->style()->polish(m_dot);
}

QString StatusPill::text() const
{
    return m_text->text();
}

} // namespace pulse::ui

