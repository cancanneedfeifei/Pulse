#include "ui/widgets/KeyValueTable.h"

#include <QGridLayout>
#include <QLabel>

namespace pulse::ui {

KeyValueTable::KeyValueTable(QWidget *parent)
    : QWidget(parent)
{
    m_grid = new QGridLayout(this);
    m_grid->setContentsMargins(0, 0, 0, 0);
    m_grid->setHorizontalSpacing(24);
    m_grid->setVerticalSpacing(8);
    m_grid->setColumnStretch(0, 0);
    m_grid->setColumnStretch(1, 1);
}

void KeyValueTable::addRow(QString key, QString value)
{
    auto *keyLabel = new QLabel(key, this);
    keyLabel->setObjectName(QStringLiteral("kvKey"));
    auto *valueLabel = new QLabel(value, this);
    valueLabel->setObjectName(QStringLiteral("kvValue"));

    m_grid->addWidget(keyLabel, m_rows, 0);
    m_grid->addWidget(valueLabel, m_rows, 1);
    ++m_rows;
}

void KeyValueTable::clear()
{
    while (QLayoutItem *item = m_grid->takeAt(0)) {
        if (QWidget *w = item->widget()) {
            w->deleteLater();
        }
        delete item;
    }
    m_rows = 0;
}

int KeyValueTable::rowCount() const
{
    return m_rows;
}

} // namespace pulse::ui
