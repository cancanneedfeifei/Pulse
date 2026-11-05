#include "ui/widgets/PageHeader.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

namespace pulse::ui {

PageHeader::PageHeader(QString title, QWidget *parent)
    : QWidget(parent)
{
    m_layout = new QHBoxLayout(this);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(16);

    auto *textColumn = new QVBoxLayout();
    textColumn->setContentsMargins(0, 0, 0, 0);
    textColumn->setSpacing(2);

    m_title = new QLabel(title, this);
    m_title->setObjectName(QStringLiteral("pageTitle"));
    textColumn->addWidget(m_title);

    m_subtitle = new QLabel(this);
    m_subtitle->setObjectName(QStringLiteral("pageSubtitle"));
    m_subtitle->hide();
    textColumn->addWidget(m_subtitle);

    m_layout->addLayout(textColumn);
    m_layout->addStretch(1);
}

QString PageHeader::title() const
{
    return m_title->text();
}

void PageHeader::setSubtitle(QString subtitle)
{
    m_subtitle->setText(subtitle);
    m_subtitle->setVisible(!subtitle.isEmpty());
}

void PageHeader::setTrailing(QWidget *widget)
{
    if (widget != nullptr) {
        m_layout->addWidget(widget);
    }
}

} // namespace pulse::ui
