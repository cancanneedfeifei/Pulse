#include "ui/widgets/MetricTile.h"

#include <QLabel>
#include <QVBoxLayout>

namespace pulse::ui {

MetricTile::MetricTile(QString label, QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);

    m_label = new QLabel(label, this);
    m_label->setObjectName(QStringLiteral("metricTileLabel"));
    layout->addWidget(m_label);

    m_value = new QLabel(QStringLiteral("N/A"), this);
    m_value->setObjectName(QStringLiteral("metricTileValue"));
    layout->addWidget(m_value);
}

void MetricTile::setValue(const core::Metric<double> &value, QString unit, int decimals)
{
    if (!value.value.has_value()) {
        m_value->setText(QStringLiteral("N/A"));
        m_value->setToolTip(value.detail);
        return;
    }

    QString text = QString::number(*value.value, 'f', decimals);
    if (!unit.isEmpty()) {
        text += QLatin1Char(' ') + unit;
    }
    m_value->setText(text);
    m_value->setToolTip(value.detail);
}

void MetricTile::setText(QString text)
{
    m_value->setText(text.isEmpty() ? QStringLiteral("N/A") : text);
}

QString MetricTile::displayedValue() const
{
    return m_value->text();
}

} // namespace pulse::ui

