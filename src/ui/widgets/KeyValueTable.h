#pragma once

#include <QWidget>

class QGridLayout;

namespace pulse::ui {

/// 两列键值表：左键（次要色）右值（主色）。
class KeyValueTable : public QWidget
{
    Q_OBJECT

public:
    explicit KeyValueTable(QWidget *parent = nullptr);

    void addRow(QString key, QString value);
    void clear();
    int rowCount() const;

private:
    QGridLayout *m_grid = nullptr;
    int m_rows = 0;
};

} // namespace pulse::ui
