#include "ui/widgets/MetricCard.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QStyle>
#include <QVBoxLayout>

#include "ui/widgets/BarMeter.h"
#include "ui/widgets/HardwareVisual.h"

namespace pulse::ui {
namespace {

HardwareKind hardwareKindFor(NavId id)
{
    switch (id) {
    case NavId::Cpu: return HardwareKind::Processor;
    case NavId::Gpu: return HardwareKind::GraphicsCard;
    case NavId::Memory: return HardwareKind::Memory;
    case NavId::Storage: return HardwareKind::Storage;
    case NavId::Network: return HardwareKind::Network;
    case NavId::Power: return HardwareKind::Power;
    case NavId::Overview: case NavId::Settings: case NavId::Count: break;
    }
    return HardwareKind::Processor;
}

} // namespace

MetricCard::MetricCard(QString title, NavId target, QWidget *parent)
    : QWidget(parent)
    , m_target(target)
{
    setObjectName(QStringLiteral("metricCard"));
    setAttribute(Qt::WA_StyledBackground, true);
    setAttribute(Qt::WA_Hover, true);
    setCursor(Qt::PointingHandCursor);

    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(14, 12, 14, 12);
    m_layout->setSpacing(3);

    auto *heading = new QHBoxLayout();
    heading->setContentsMargins(0, 0, 0, 0);
    heading->setSpacing(6);

    m_title = new QLabel(title, this);
    m_title->setObjectName(QStringLiteral("cardTitle"));
    heading->addWidget(m_title);
    heading->addStretch(1);
    auto *hint = new QLabel(QStringLiteral("实时"), this);
    hint->setObjectName(QStringLiteral("cardHint"));
    heading->addWidget(hint);
    m_layout->addLayout(heading);

    auto *body = new QHBoxLayout();
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(2);
    m_contentLayout = new QVBoxLayout();
    m_contentLayout->setContentsMargins(0, 0, 0, 0);
    m_contentLayout->setSpacing(4);

    auto *valueRow = new QHBoxLayout();
    valueRow->setContentsMargins(0, 0, 0, 0);
    valueRow->setSpacing(4);

    m_primary = new QLabel(QStringLiteral("N/A"), this);
    m_primary->setObjectName(QStringLiteral("cardPrimary"));
    valueRow->addWidget(m_primary, 0, Qt::AlignBottom);

    m_unit = new QLabel(this);
    m_unit->setObjectName(QStringLiteral("cardUnit"));
    valueRow->addWidget(m_unit, 0, Qt::AlignBottom);
    valueRow->addStretch(1);

    m_contentLayout->addLayout(valueRow);

    m_secondary = new QLabel(this);
    m_secondary->setObjectName(QStringLiteral("cardSecondary"));
    m_contentLayout->addWidget(m_secondary);

    m_reference = new QLabel(this);
    m_reference->setObjectName(QStringLiteral("cardReference"));
    m_reference->hide();
    m_contentLayout->addWidget(m_reference);

    m_meterHost = new QWidget(this);
    auto *meterLayout = new QVBoxLayout(m_meterHost);
    meterLayout->setContentsMargins(0, 0, 0, 0);
    auto *meter = new BarMeter(m_meterHost);
    meter->setObjectName(QStringLiteral("cardMeter"));
    meterLayout->addWidget(meter);
    m_meterHost->hide();
    m_contentLayout->addWidget(m_meterHost);

    body->addLayout(m_contentLayout, 3);
    m_visual = new HardwareVisual(hardwareKindFor(target), this);
    m_visual->setObjectName(QStringLiteral("cardHardwareVisual"));
    m_visual->setMinimumWidth(96);
    m_visual->setMaximumWidth(138);
    body->addWidget(m_visual, 2);
    m_layout->addLayout(body, 1);

    m_spark = new LineChart(this);
    m_spark->setObjectName(QStringLiteral("cardSpark"));
    m_spark->setMode(ChartMode::Spark);
    m_spark->setMinimumHeight(32);
    m_spark->setMaximumHeight(42);
    m_spark->hide();
    m_layout->addWidget(m_spark);

    m_footer = new QLabel(this);
    m_footer->setObjectName(QStringLiteral("cardFooter"));
    m_layout->addWidget(m_footer);

}

void MetricCard::setPrimary(const core::Metric<double> &value, QString unit, int decimals)
{
    if (!value.value.has_value()) {
        m_primary->setText(QStringLiteral("N/A"));
        m_unit->clear();
        return;
    }
    m_primary->setText(QString::number(*value.value, 'f', decimals));
    m_unit->setText(unit);
}

void MetricCard::setSecondaryText(QString text)
{
    m_secondary->setText(text);
    m_secondary->setVisible(!text.isEmpty());
}

void MetricCard::setReference(QString text, bool warn)
{
    m_reference->setText(text);
    m_reference->setVisible(!text.isEmpty());
    if (m_reference->property("warn").toBool() != warn) {
        m_reference->setProperty("warn", warn);
        m_reference->style()->unpolish(m_reference);
        m_reference->style()->polish(m_reference);
    }
}

void MetricCard::setSecondaryMeter(const core::Metric<double> &percent)
{
    m_meterHost->setVisible(true);
    auto *meter = m_meterHost->findChild<BarMeter *>(QStringLiteral("cardMeter"));
    if (meter != nullptr) {
        meter->setValue(percent);
    }
    if (percent.value.has_value()) {
        m_secondary->setText(QStringLiteral("%1%").arg(QString::number(*percent.value, 'f', 0)));
    }
}

void MetricCard::setSecondaryMeterVisible(bool visible)
{
    m_meterHost->setVisible(visible);
}

void MetricCard::setFooter(QString text)
{
    m_footer->setText(text);
    m_footer->setVisible(!text.isEmpty());
}

void MetricCard::setSpark(std::vector<Series> series)
{
    m_spark->setVisible(!series.empty());
    m_spark->setSeries(std::move(series));
}

void MetricCard::setActivity(const core::Metric<double> &percent)
{
    m_visual->setActivity(percent);
}

QString MetricCard::primaryText() const
{
    return m_primary->text();
}

void MetricCard::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && rect().contains(event->position().toPoint())) {
        emit navigateRequested(m_target);
    }
    QWidget::mouseReleaseEvent(event);
}

} // namespace pulse::ui

