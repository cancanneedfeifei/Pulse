#include "ui/widgets/MetricCard.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QVBoxLayout>

#include "ui/widgets/BarMeter.h"

namespace pulse::ui {

MetricCard::MetricCard(QString title, NavId target, QWidget *parent)
    : QWidget(parent)
    , m_target(target)
{
    setObjectName(QStringLiteral("metricCard"));
    setAttribute(Qt::WA_StyledBackground, true);
    setAttribute(Qt::WA_Hover, true);
    setCursor(Qt::PointingHandCursor);

    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(16, 14, 16, 14);
    m_layout->setSpacing(6);

    m_title = new QLabel(title, this);
    m_title->setObjectName(QStringLiteral("cardTitle"));
    m_layout->addWidget(m_title);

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

    m_layout->addLayout(valueRow);

    m_secondary = new QLabel(this);
    m_secondary->setObjectName(QStringLiteral("cardSecondary"));
    m_layout->addWidget(m_secondary);

    m_meterHost = new QWidget(this);
    auto *meterLayout = new QVBoxLayout(m_meterHost);
    meterLayout->setContentsMargins(0, 0, 0, 0);
    auto *meter = new BarMeter(m_meterHost);
    meter->setObjectName(QStringLiteral("cardMeter"));
    meterLayout->addWidget(meter);
    m_meterHost->hide();
    m_layout->addWidget(m_meterHost);

    m_spark = new LineChart(this);
    m_spark->setObjectName(QStringLiteral("cardSpark"));
    m_spark->setMode(ChartMode::Spark);
    m_spark->setMinimumHeight(48);
    m_spark->hide();
    m_layout->addWidget(m_spark, 1);

    m_footer = new QLabel(this);
    m_footer->setObjectName(QStringLiteral("cardFooter"));
    m_layout->addWidget(m_footer);

    m_layout->addStretch(1);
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

