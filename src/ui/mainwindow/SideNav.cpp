#include "ui/mainwindow/SideNav.h"

#include <QButtonGroup>
#include <QFrame>
#include <QPushButton>
#include <QVBoxLayout>

#include "ui/theme/Theme.h"

namespace pulse::ui {

SideNav::SideNav(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("sideNav"));
    setFixedWidth(220);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 16, 8, 16);
    layout->setSpacing(2);

    m_group = new QButtonGroup(this);
    m_group->setExclusive(true);

    for (int i = 0; i < kNavCount; ++i) {
        const auto id = static_cast<NavId>(i);

        auto *button = new QPushButton(navLabel(id), this);
        button->setObjectName(QStringLiteral("navButton"));
        button->setCheckable(true);
        button->setCursor(Qt::PointingHandCursor);
        button->setFixedHeight(40);
        button->setProperty("navId", static_cast<int>(id));

        if (id == NavId::Settings) {
            auto *separator = new QFrame(this);
            separator->setObjectName(QStringLiteral("navSeparator"));
            separator->setFrameShape(QFrame::HLine);
            separator->setFixedHeight(1);
            layout->addSpacing(8);
            layout->addWidget(separator);
            layout->addSpacing(8);
        }

        layout->addWidget(button);
        m_group->addButton(button, i);
        m_buttons.append(button);

        connect(button, &QPushButton::clicked, this, [this, id]() {
            emit navRequested(id);
        });
    }

    layout->addStretch(1);

    if (!m_buttons.isEmpty()) {
        m_buttons.first()->setChecked(true);
    }
}

int SideNav::count() const
{
    return m_buttons.size();
}

QPushButton *SideNav::buttonAt(int index) const
{
    if (index < 0 || index >= m_buttons.size()) {
        return nullptr;
    }
    return m_buttons.at(index);
}

void SideNav::setCurrent(NavId id)
{
    const int index = static_cast<int>(id);
    if (index >= 0 && index < m_buttons.size()) {
        m_buttons.at(index)->setChecked(true);
    }
}

NavId SideNav::current() const
{
    const int id = m_group->checkedId();
    return id < 0 ? NavId::Overview : static_cast<NavId>(id);
}

} // namespace pulse::ui
