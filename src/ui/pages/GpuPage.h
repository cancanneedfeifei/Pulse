#pragma once

#include <QString>
#include <QStringList>
#include <vector>

#include "core/model/SystemSnapshot.h"
#include "ui/pages/Page.h"

class QButtonGroup;
class QLabel;
class QHBoxLayout;
class QWidget;

namespace pulse::ui {

class KeyValueTable;
class LineChart;
class MetricTile;
class HardwareHero;
class RangeSelector;
class BarMeter;

class GpuPage : public Page
{
    Q_OBJECT

public:
    explicit GpuPage(QWidget *parent = nullptr);
    void setSnapshot(const core::SystemSnapshot &snapshot) override;
    void applyHistory(const core::HistorySnapshot &history) override;

private:
    /// 设备稳定标识：VendorId + DeviceId + 设备名（GpuInfo 无 LUID 字段，模型不得修改）。
    static QString deviceKey(const core::GpuInfo &gpu);

    void rebuildSelector(const std::vector<core::GpuInfo> &gpus);
    void render();
    void renderCharts();
    void updateMemorySection(const core::GpuInfo &gpu);
    const core::GpuInfo *resolveSelected();

    MetricTile *m_a = nullptr;
    MetricTile *m_b = nullptr;
    MetricTile *m_c = nullptr;
    MetricTile *m_d = nullptr;
    LineChart *m_chart = nullptr;
    LineChart *m_tempChart = nullptr;
    LineChart *m_memChart = nullptr;
    QLabel *m_memText = nullptr;
    QLabel *m_memPercent = nullptr;
    QLabel *m_memFree = nullptr;
    BarMeter *m_memMeter = nullptr;
    RangeSelector *m_range = nullptr;
    core::HistorySnapshot m_history;
    int m_rangeSeconds = 60;
    KeyValueTable *m_table = nullptr;
    HardwareHero *m_hero = nullptr;

    QWidget *m_selectorHost = nullptr;
    QHBoxLayout *m_selectorLayout = nullptr;
    QButtonGroup *m_selectorGroup = nullptr;

    core::SystemSnapshot m_snapshot;   ///< 最近一次快照，供切换时重绘
    QString m_selectedKey;             ///< 当前选中的设备标识
    QStringList m_selectorKeys;        ///< 选择器按钮对应的设备标识（按创建顺序）
};

} // namespace pulse::ui
