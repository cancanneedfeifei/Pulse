#include "ui/widgets/RangeSelector.h"

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QPushButton>

namespace pulse::ui {
namespace {

struct RangeOption {
    int seconds;
    QString label;
};

const RangeOption kOptions[] = {
    {60, QStringLiteral("1 分钟")},
    {180, QStringLiteral("3 分钟")},
    {300, QStringLiteral("5 分钟")},
};

} // namespace

RangeSelector::RangeSelector(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("rangeSelector"));

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);

    m_group = new QButtonGroup(this);
    m_group->setExclusive(true);

    for (const auto &option : kOptions) {
        auto *button = new QPushButton(option.label, this);
        button->setObjectName(QStringLiteral("rangeButton"));
        button->setCheckable(true);
        button->setCursor(Qt::PointingHandCursor);
        m_group->addButton(button, option.seconds);
        layout->addWidget(button);
    }
    layout->addStretch(1);

    connect(m_group, &QButtonGroup::idClicked, this, [this](int id) {
        m_rangeSeconds = id;
        emit rangeChanged(m_rangeSeconds);
    });

    setRangeSeconds(m_rangeSeconds);
}

void RangeSelector::setRangeSeconds(int seconds)
{
    for (int option : {60, 180, 300}) {
        if (QAbstractButton *button = m_group->button(option)) {
            button->setChecked(seconds == option);
        }
    }
    m_rangeSeconds = seconds;
}

} // namespace pulse::ui