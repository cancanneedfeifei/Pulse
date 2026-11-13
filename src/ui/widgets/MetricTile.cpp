#include "ui/widgets/MetricTile.h"

#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

namespace pulse::ui {

MetricTile::MetricTile(QString label, QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("metricTileCard"));
    setAttribute(Qt::WA_StyledBackground, true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(6);

    m_label = new QLabel(label, this);
    m_label->setObjectName(QStringLiteral("metricTileLabel"));
    layout->addWidget(m_label);

    auto *valueRow = new QHBoxLayout();
    valueRow->setContentsMargins(0, 0, 0, 0);
    valueRow->setSpacing(6);

    m_value = new QLabel(QStringLiteral("N/A"), this);
    m_value->setObjectName(QStringLiteral("metricTileValue"));
    valueRow->addWidget(m_value, 0, Qt::AlignVCenter);

    m_staleDot = new QLabel(QStringLiteral("●"), this);
    m_staleDot->setObjectName(QStringLiteral("staleDot"));
    m_staleDot->hide();
    valueRow->addWidget(m_staleDot, 0, Qt::AlignVCenter);

    valueRow->addStretch(1);
    layout->addLayout(valueRow);
    layout->addStretch(1);
}

void MetricTile::setValue(const core::Metric<double> &value, QString unit, int decimals,
                          qint64 sampledAtMs)
{
    if (!value.value.has_value()) {
        m_value->setText(QStringLiteral("N/A"));
        m_value->setToolTip(value.detail);
        m_staleDot->hide();
        return;
    }

    QString text = QString::number(*value.value, 'f', decimals);
    if (!unit.isEmpty()) {
        text += QLatin1Char(' ') + unit;
    }
    m_value->setText(text);

    const bool stale = value.status == core::DataStatus::Stale;
    m_staleDot->setVisible(stale);

    QString tooltip = value.detail;
    if (stale && sampledAtMs > 0) {
        tooltip = QStringLiteral("Last sampled: %1")
                      .arg(QDateTime::fromMSecsSinceEpoch(sampledAtMs).toString(QStringLiteral("HH:mm:ss")));
    }
    m_value->setToolTip(tooltip);
    if (m_staleDot->isVisible()) {
        m_staleDot->setToolTip(tooltip);
    }
}

void MetricTile::setText(QString text)
{
    m_value->setText(text.isEmpty() ? QStringLiteral("N/A") : text);
    m_staleDot->hide();
}

QString MetricTile::displayedValue() const
{
    return m_value->text();
}

bool MetricTile::isStaleMarkerVisible() const
{
    return m_staleDot->isVisible();
}

} // namespace pulse::ui