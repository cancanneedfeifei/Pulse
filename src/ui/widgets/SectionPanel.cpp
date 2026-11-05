#include "ui/widgets/SectionPanel.h"

#include <QLabel>
#include <QVBoxLayout>

#include "ui/theme/Theme.h"

namespace pulse::ui {

SectionPanel::SectionPanel(QString title, QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("sectionPanel"));
    setAttribute(Qt::WA_StyledBackground, true);

    const auto &m = theme::metrics();

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(m.cardPadding, m.cardPadding, m.cardPadding, m.cardPadding);
    layout->setSpacing(12);

    m_title = new QLabel(title, this);
    m_title->setObjectName(QStringLiteral("sectionTitle"));
    layout->addWidget(m_title);

    m_body = new QVBoxLayout();
    m_body->setContentsMargins(0, 0, 0, 0);
    m_body->setSpacing(8);
    layout->addLayout(m_body);
}

void SectionPanel::setContent(QWidget *content)
{
    if (content != nullptr) {
        m_body->addWidget(content);
    }
}

} // namespace pulse::ui
