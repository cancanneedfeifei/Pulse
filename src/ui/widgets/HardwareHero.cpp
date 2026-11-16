#include "ui/widgets/HardwareHero.h"

#include <QHBoxLayout>
#include <QLabel>

#include <utility>

#include "ui/theme/Theme.h"

namespace pulse::ui {

HardwareHero::HardwareHero(HardwareKind kind, QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("hardwareHero"));
    setAttribute(Qt::WA_StyledBackground, true);

    auto *layout = new QHBoxLayout(this);
    const auto &metrics = theme::metrics();
    layout->setContentsMargins(metrics.cardPadding, 12, metrics.cardPadding, 12);
    layout->setSpacing(12);

    m_visual = new HardwareVisual(kind, this);
    m_visual->setObjectName(QStringLiteral("hardwareVisual"));
    m_visual->setMinimumSize(240, 132);
    m_visual->setMaximumWidth(360);
    layout->addWidget(m_visual, 2);

    auto *copy = new QVBoxLayout();
    copy->setContentsMargins(0, 0, 0, 0);
    copy->setSpacing(8);

    auto *eyebrow = new QLabel(QStringLiteral("硬件信息"), this);
    eyebrow->setObjectName(QStringLiteral("hardwareEyebrow"));
    copy->addWidget(eyebrow);

    m_title = new QLabel(QStringLiteral("设备信息读取中"), this);
    m_title->setObjectName(QStringLiteral("hardwareName"));
    m_title->setWordWrap(true);
    copy->addWidget(m_title);

    m_detail = new QLabel(QStringLiteral("示意造型 · 指标以当前设备采样结果为准"), this);
    m_detail->setObjectName(QStringLiteral("hardwareDetail"));
    m_detail->setWordWrap(true);
    copy->addWidget(m_detail);
    copy->addStretch(1);

    layout->addLayout(copy, 3);
}

void HardwareHero::setSummary(QString title, QString detail)
{
    m_title->setText(title.isEmpty() ? QStringLiteral("N/A") : std::move(title));
    m_detail->setText(detail.isEmpty() ? QStringLiteral("N/A") : std::move(detail));
}

void HardwareHero::setActivity(const core::Metric<double> &percent)
{
    m_visual->setActivity(percent);
}

} // namespace pulse::ui
