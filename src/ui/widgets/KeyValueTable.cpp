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

void KeyValueTable::ensureRows(int count)
{
    while (m_keys.size() < count) {
        const int row = m_keys.size();
        auto *keyLabel = new QLabel(this);
        keyLabel->setObjectName(QStringLiteral("kvKey"));
        auto *valueLabel = new QLabel(this);
        valueLabel->setObjectName(QStringLiteral("kvValue"));

        m_grid->addWidget(keyLabel, row, 0);
        m_grid->addWidget(valueLabel, row, 1);
        m_keys.append(keyLabel);
        m_values.append(valueLabel);
    }
}

void KeyValueTable::addRow(QString key, QString value)
{
    ensureRows(m_rows + 1);
    m_keys.at(m_rows)->setText(key);
    m_values.at(m_rows)->setText(value);
    ++m_rows;
}

void KeyValueTable::setRows(const QList<QPair<QString, QString>> &rows)
{
    ensureRows(rows.size());

    for (int i = 0; i < rows.size(); ++i) {
        m_keys.at(i)->setText(rows.at(i).first);
        m_values.at(i)->setText(rows.at(i).second);
    }

    // 行数变少（切换磁盘/卷数变化）才真正摘掉多余行
    while (m_keys.size() > rows.size()) {
        QLabel *keyLabel = m_keys.takeLast();
        QLabel *valueLabel = m_values.takeLast();
        m_grid->removeWidget(keyLabel);
        m_grid->removeWidget(valueLabel);
        delete keyLabel;
        delete valueLabel;
    }
    m_rows = rows.size();
}

void KeyValueTable::clear()
{
    for (QLabel *label : m_keys) {
        m_grid->removeWidget(label);
        delete label;
    }
    m_keys.clear();
    for (QLabel *label : m_values) {
        m_grid->removeWidget(label);
        delete label;
    }
    m_values.clear();
    m_rows = 0;
}

int KeyValueTable::rowCount() const
{
    return m_rows;
}

} // namespace pulse::ui
