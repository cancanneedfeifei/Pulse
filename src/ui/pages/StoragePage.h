#pragma once

#include <QString>
#include <QStringList>
#include <vector>

#include "core/model/SystemSnapshot.h"
#include "ui/pages/Page.h"

class QButtonGroup;
class QHBoxLayout;
class QWidget;

namespace pulse::ui {

class KeyValueTable;
class LineChart;
class MetricTile;
class RangeSelector;
class HardwareHero;

class StoragePage : public Page
{
    Q_OBJECT

public:
    explicit StoragePage(QWidget *parent = nullptr);
    void setSnapshot(const core::SystemSnapshot &snapshot) override;
    void applyHistory(const core::HistorySnapshot &history) override;
    void setChartRangeSeconds(int seconds) override;

private:
    /// 磁盘稳定标识：PhysicalDriveN 的 N + 型号；不参与排序与挂载顺序。
    static QString diskKey(const core::PhysicalDiskInfo &disk);

    void rebuildSelector(const std::vector<core::PhysicalDiskInfo> &disks);
    void render();
    const core::PhysicalDiskInfo *resolveSelected();

    MetricTile *m_a = nullptr;
    MetricTile *m_b = nullptr;
    MetricTile *m_c = nullptr;
    MetricTile *m_d = nullptr;
    LineChart *m_chart = nullptr;
    RangeSelector *m_range = nullptr;
    core::HistorySnapshot m_history;
    int m_rangeSeconds = 60;
    void renderChart();
    KeyValueTable *m_table = nullptr;
    HardwareHero *m_hero = nullptr;

    QWidget *m_selectorHost = nullptr;
    QHBoxLayout *m_selectorLayout = nullptr;
    QButtonGroup *m_selectorGroup = nullptr;

    core::SystemSnapshot m_snapshot;   ///< 最近一次快照，供切换时重绘
    QString m_selectedKey;             ///< 当前选中的磁盘标识
    QStringList m_selectorKeys;        ///< 选择器按钮对应的磁盘标识（按创建顺序）
    int m_selectedDiskIndex = -1;      ///< 选中磁盘的 PhysicalDriveN（-1 = 无）
};

} // namespace pulse::ui
