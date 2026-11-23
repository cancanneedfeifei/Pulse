#pragma once

#include <QList>
#include <QPair>
#include <QString>
#include <QWidget>

class QGridLayout;
class QLabel;

namespace pulse::ui {

/// 两列键值表：左键（次要色）右值（主色）。
class KeyValueTable : public QWidget
{
    Q_OBJECT

public:
    explicit KeyValueTable(QWidget *parent = nullptr);

    void addRow(QString key, QString value);

    /// 整体刷新：行数不变时只改文本、复用控件。
    /// 每秒 clear()+addRow() 会让表格高度瞬间归零，外层 QScrollArea 据此把滚动条夹回上方
    /// （表现为页面滚到底后自动上跳），因此周期性刷新必须走本接口。
    void setRows(const QList<QPair<QString, QString>> &rows);

    void clear();
    int rowCount() const;

private:
    /// 按需补齐到 count 行；已有行原地复用。
    void ensureRows(int count);

    QGridLayout *m_grid = nullptr;
    QList<QLabel *> m_keys;
    QList<QLabel *> m_values;
    int m_rows = 0;
};

} // namespace pulse::ui
