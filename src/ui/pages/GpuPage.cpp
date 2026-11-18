#include "ui/pages/GpuPage.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <algorithm>

#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include "core/model/SystemSnapshot.h"
#include "ui/theme/Theme.h"
#include "ui/widgets/HardwareHero.h"
#include "ui/widgets/BarMeter.h"
#include "ui/widgets/KeyValueTable.h"
#include "ui/widgets/LineChart.h"
#include "ui/widgets/MetricTile.h"
#include "ui/widgets/PageHeader.h"
#include "ui/widgets/RangeSelector.h"
#include "ui/widgets/SectionPanel.h"

namespace pulse::ui {
namespace {

constexpr double kGb = 1024.0 * 1024.0 * 1024.0;

QString typeText(core::GpuType type)
{
    switch (type) {
    case core::GpuType::Integrated: return QStringLiteral("核显");
    case core::GpuType::Discrete: return QStringLiteral("独立显卡");
    case core::GpuType::Unknown: break;
    }
    return QStringLiteral("类型未知");
}

QString sensorStateText(const core::GpuSensorState &state)
{
    switch (state.status) {
    case core::SensorStatus::Supported: return QStringLiteral("支持");
    case core::SensorStatus::Unsupported: return QStringLiteral("不支持");
    case core::SensorStatus::Unavailable: return QStringLiteral("不可用");
    case core::SensorStatus::PermissionDenied: return QStringLiteral("权限不足");
    case core::SensorStatus::Error: return QStringLiteral("读取失败");
    case core::SensorStatus::Unknown: break;
    }
    return QStringLiteral("未知");
}

QString metricText(const core::Metric<double> &metric, int decimals, const QString &unit)
{
    if (!metric.value.has_value()) {
        return QStringLiteral("N/A");
    }
    QString text = QString::number(*metric.value, 'f', decimals);
    if (!unit.isEmpty()) {
        text += QLatin1Char(' ') + unit;
    }
    return text;
}

QString gbText(quint64 bytes)
{
    return QStringLiteral("%1 GB").arg(
        QString::number(static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0), 'f', 1));
}

QString memoryText(const core::GpuInfo &gpu)
{
    if (!gpu.vramUsedBytes.value.has_value() || !gpu.vramTotalBytes.value.has_value()) {
        return QStringLiteral("N/A");
    }
    const double used = static_cast<double>(*gpu.vramUsedBytes.value) / kGb;
    const double total = static_cast<double>(*gpu.vramTotalBytes.value) / kGb;
    return QStringLiteral("%1 / %2 GB").arg(QString::number(used, 'f', 1),
                                            QString::number(total, 'f', 1));
}
} // namespace

GpuPage::GpuPage(QWidget *parent)
    : Page(parent)
{
    setObjectName(QStringLiteral("gpuPage"));

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(16);

    auto *header = new PageHeader(QStringLiteral("GPU"), this);
    outer->addWidget(header);

    // 多 GPU 选择器：单卡时隐藏
    m_selectorHost = new QWidget(this);
    m_selectorHost->setObjectName(QStringLiteral("gpuSelector"));
    m_selectorLayout = new QHBoxLayout(m_selectorHost);
    m_selectorLayout->setContentsMargins(0, 0, 0, 0);
    m_selectorLayout->setSpacing(8);
    m_selectorHost->setVisible(false);

    m_selectorGroup = new QButtonGroup(this);
    m_selectorGroup->setExclusive(true);
    connect(m_selectorGroup, &QButtonGroup::idClicked, this, [this](int id) {
        if (id < 0 || id >= m_selectorKeys.size()) {
            return;
        }
        m_selectedKey = m_selectorKeys.at(id);
        render();
        renderCharts();
    });
    outer->addWidget(m_selectorHost);

    m_hero = new HardwareHero(HardwareKind::GraphicsCard, this);
    outer->addWidget(m_hero);

    // 使用率 = PDH GPU Engine 聚合口径，不是厂商原生利用率
    m_a = new MetricTile(QStringLiteral("使用率（PDH 聚合）"), this);
    m_b = new MetricTile(QStringLiteral("温度"), this);
    m_c = new MetricTile(QStringLiteral("VRAM 已用"), this);
    m_d = new MetricTile(QStringLiteral("功耗"), this);
    auto *row = new QHBoxLayout();
    row->setSpacing(32);
    row->addWidget(m_a);
    row->addWidget(m_b);
    row->addWidget(m_c);
    row->addWidget(m_d);
    row->addStretch(1);
    outer->addLayout(row);

    m_range = new RangeSelector(this);
    connect(m_range, &RangeSelector::rangeChanged, this, [this](int seconds) {
        m_rangeSeconds = seconds;
        renderCharts();
    });
    outer->addWidget(m_range);

    auto *usagePanel = new SectionPanel(QStringLiteral("使用率历史"), this);
    m_chart = new LineChart(this);
    m_chart->setMode(ChartMode::Axis);
    m_chart->setRange(0.0, 100.0);
    m_chart->setMinimumHeight(150);
    usagePanel->setContent(m_chart);
    outer->addWidget(usagePanel);

    auto *tempPanel = new SectionPanel(QStringLiteral("温度历史"), this);
    m_tempChart = new LineChart(this);
    m_tempChart->setMode(ChartMode::Axis);
    m_tempChart->setRange(0.0, 110.0);
    m_tempChart->setMinimumHeight(150);
    tempPanel->setContent(m_tempChart);
    outer->addWidget(tempPanel);

    auto *memoryPanel = new SectionPanel(QStringLiteral("显存"), this);
    auto *memoryBody = new QWidget(memoryPanel);
    auto *memoryLayout = new QVBoxLayout(memoryBody);
    memoryLayout->setContentsMargins(0, 0, 0, 0);
    memoryLayout->setSpacing(6);

    auto *memoryRow = new QHBoxLayout();
    memoryRow->setContentsMargins(0, 0, 0, 0);
    m_memText = new QLabel(QStringLiteral("N/A"), memoryBody);
    m_memText->setObjectName(QStringLiteral("gpuMemoryText"));
    m_memPercent = new QLabel(QStringLiteral("N/A"), memoryBody);
    m_memPercent->setObjectName(QStringLiteral("gpuMemoryPercent"));
    memoryRow->addWidget(m_memText);
    memoryRow->addStretch(1);
    memoryRow->addWidget(m_memPercent);
    memoryLayout->addLayout(memoryRow);

    m_memMeter = new BarMeter(memoryBody);
    m_memMeter->setObjectName(QStringLiteral("gpuMemoryMeter"));
    memoryLayout->addWidget(m_memMeter);

    m_memFree = new QLabel(QStringLiteral("N/A"), memoryBody);
    m_memFree->setObjectName(QStringLiteral("gpuMemoryFree"));
    memoryLayout->addWidget(m_memFree);

    memoryPanel->setContent(memoryBody);
    outer->addWidget(memoryPanel);

    auto *memoryChartPanel = new SectionPanel(QStringLiteral("显存历史"), this);
    m_memChart = new LineChart(this);
    m_memChart->setMode(ChartMode::Axis);
    m_memChart->setRange(0.0, 8.0);
    m_memChart->setMinimumHeight(150);
    memoryChartPanel->setContent(m_memChart);
    outer->addWidget(memoryChartPanel);

    auto *panel = new SectionPanel(QStringLiteral("详情"), this);
    m_table = new KeyValueTable(this);
    panel->setContent(m_table);
    outer->addWidget(panel);
    outer->addStretch(1);
}

QString GpuPage::deviceKey(const core::GpuInfo &gpu)
{
    // GpuInfo 无 LUID 字段（模型锁定），用厂商 + 设备 ID + 名称作为稳定组合键。
    return QStringLiteral("%1:%2:%3")
        .arg(static_cast<int>(gpu.vendorId))
        .arg(static_cast<int>(gpu.deviceId))
        .arg(gpu.name);
}

void GpuPage::setSnapshot(const core::SystemSnapshot &snapshot)
{
    m_snapshot = snapshot;
    rebuildSelector(m_snapshot.gpus);
    render();
}

void GpuPage::rebuildSelector(const std::vector<core::GpuInfo> &gpus)
{
    QStringList keys;
    keys.reserve(static_cast<int>(gpus.size()));
    for (const auto &gpu : gpus) {
        keys.append(deviceKey(gpu));
    }

    m_selectorHost->setVisible(gpus.size() > 1);
    if (keys == m_selectorKeys) {
        return;   // 设备集合未变，无需重建按钮
    }

    const auto buttons = m_selectorGroup->buttons();
    for (QAbstractButton *button : buttons) {
        m_selectorGroup->removeButton(button);
        delete button;
    }
    while (QLayoutItem *item = m_selectorLayout->takeAt(0)) {
        delete item;
    }

    m_selectorKeys = keys;
    for (int i = 0; i < static_cast<int>(gpus.size()); ++i) {
        const auto &gpu = gpus.at(static_cast<size_t>(i));
        auto *button = new QPushButton(gpu.name.isEmpty() ? QStringLiteral("GPU %1").arg(i + 1)
                                                          : gpu.name,
                                       m_selectorHost);
        button->setObjectName(QStringLiteral("gpuSelectorButton"));
        button->setCheckable(true);
        button->setCursor(Qt::PointingHandCursor);
        m_selectorGroup->addButton(button, i);
        m_selectorLayout->addWidget(button);
    }
    m_selectorLayout->addStretch(1);
}

const core::GpuInfo *GpuPage::resolveSelected()
{
    const auto &gpus = m_snapshot.gpus;
    if (gpus.empty()) {
        m_selectedKey.clear();
        return nullptr;
    }

    if (!m_selectedKey.isEmpty()) {
        for (const auto &gpu : gpus) {
            if (deviceKey(gpu) == m_selectedKey) {
                return &gpu;
            }
        }
    }

    // 选中设备消失：回退主 GPU，其次第一块
    const core::GpuInfo *fallback = nullptr;
    for (const auto &gpu : gpus) {
        if (gpu.isPrimary) {
            fallback = &gpu;
            break;
        }
    }
    if (fallback == nullptr) {
        fallback = &gpus.front();
    }
    m_selectedKey = deviceKey(*fallback);
    return fallback;
}

void GpuPage::render()
{
    const core::GpuInfo *selected = resolveSelected();
    if (selected == nullptr) {
        m_hero->setSummary(QStringLiteral("未检测到 GPU"), QStringLiteral("GPU 数据不可用"));
        m_hero->setActivity(core::Metric<double>::unavailable(QStringLiteral("无 GPU")));
        const core::Metric<double> missing = core::Metric<double>::unavailable();
        m_a->setValue(missing, QString(), 0);
        m_b->setValue(missing, QString(), 0);
        m_c->setValue(missing, QString(), 0);
        m_d->setValue(missing, QString(), 0);
        m_chart->setSeries({});
        m_table->clear();
        return;
    }

    // 同步选择器选中态（阻断信号，避免重入 render）
    const auto buttons = m_selectorGroup->buttons();
    for (QAbstractButton *button : buttons) {
        const int id = m_selectorGroup->id(button);
        if (id < 0 || id >= m_selectorKeys.size()) {
            continue;
        }
        QSignalBlocker blocker(button);
        button->setChecked(m_selectorKeys.at(id) == m_selectedKey);
    }

    const core::GpuInfo &gpu = *selected;

    m_hero->setSummary(gpu.name.isEmpty() ? QStringLiteral("GPU 型号 N/A") : gpu.name,
                       QStringLiteral("%1 · %2")
                           .arg(gpu.vendor.isEmpty() ? QStringLiteral("厂商 N/A") : gpu.vendor,
                                typeText(gpu.type)));
    m_hero->setActivity(gpu.usagePercent);

    m_a->setValue(gpu.usagePercent, QStringLiteral("%"), 0);
    m_b->setValue(gpu.temperatureC, QStringLiteral("°C"), 0);
    if (gpu.vramUsedBytes.value.has_value()) {
        m_c->setValue(core::Metric<double>::available(
                          static_cast<double>(*gpu.vramUsedBytes.value) / kGb),
                      QStringLiteral("GB"), 1);
    } else {
        m_c->setValue(core::Metric<double>::unavailable(), QString(), 0);
    }
    m_d->setValue(gpu.powerW, QStringLiteral("W"), 1);
    updateMemorySection(gpu);

    m_table->clear();
    m_table->addRow(QStringLiteral("型号"), gpu.name.isEmpty() ? QStringLiteral("N/A") : gpu.name);
    m_table->addRow(QStringLiteral("厂商"), gpu.vendor.isEmpty() ? QStringLiteral("N/A") : gpu.vendor);
    m_table->addRow(QStringLiteral("类型"), typeText(gpu.type));
    m_table->addRow(QStringLiteral("使用率"), metricText(gpu.usagePercent, 0, QStringLiteral("%")));
    m_table->addRow(QStringLiteral("温度"), metricText(gpu.temperatureC, 0, QStringLiteral("°C")));
    m_table->addRow(QStringLiteral("显存温度"),
                    metricText(gpu.memoryTemperatureC, 0, QStringLiteral("°C")));
    m_table->addRow(QStringLiteral("显存"), memoryText(gpu));
    m_table->addRow(QStringLiteral("显存剩余"),
                    gpu.vramFreeBytes.value.has_value() ? gbText(*gpu.vramFreeBytes.value)
                                                        : QStringLiteral("N/A"));
    m_table->addRow(QStringLiteral("核心频率"), metricText(gpu.coreClockMHz, 0, QStringLiteral("MHz")));
    m_table->addRow(QStringLiteral("显存频率"), metricText(gpu.memoryClockMHz, 0, QStringLiteral("MHz")));
    m_table->addRow(QStringLiteral("功耗"), metricText(gpu.powerW, 1, QStringLiteral("W")));
    m_table->addRow(QStringLiteral("风扇"), metricText(gpu.fanPercent, 0, QStringLiteral("%")));
    m_table->addRow(QStringLiteral("传感器状态"),
                    QStringLiteral("温度 %1 · 功耗 %2 · 频率 %3")
                        .arg(sensorStateText(gpu.temperatureStatus),
                             sensorStateText(gpu.powerStatus),
                             sensorStateText(gpu.clockStatus)));
}

void GpuPage::applyHistory(const core::HistorySnapshot &history)
{
    m_history = history;
    renderCharts();
}

void GpuPage::renderCharts()
{
    if (m_range == nullptr) {
        return;
    }

    const core::GpuHistoryEntry *entry = m_history.gpu(m_selectedKey);
    const qint64 now = m_history.cpuUsage.isEmpty()
                           ? QDateTime::currentMSecsSinceEpoch()
                           : m_history.cpuUsage.timestampsMs.back();

    m_chart->setTimeSpanSeconds(m_rangeSeconds);
    m_chart->setUnitSuffix(QStringLiteral("%"));
    m_chart->setRange(0.0, 100.0);
    m_tempChart->setTimeSpanSeconds(m_rangeSeconds);
    m_tempChart->setUnitSuffix(QStringLiteral("°C"));

    if (entry == nullptr) {
        m_chart->setSeries({});
        m_tempChart->setSeries({});
        m_memChart->setTimeSpanSeconds(m_rangeSeconds);
        m_memChart->setSeries({});
        return;
    }

    const auto usage = entry->usage.window(now, m_rangeSeconds);
    const auto temperature = entry->temperature.window(now, m_rangeSeconds);

    double peak = 0.0;
    for (const auto &value : temperature.values) {
        if (value.has_value()) {
            peak = std::max(peak, *value);
        }
    }
    m_tempChart->setRange(0.0, std::max(100.0, peak * 1.1));

    m_chart->setSeries({Series{theme::colors().primary, usage.values}});
    m_tempChart->setSeries({Series{theme::colors().purple, temperature.values}});

    // F2：显存已用（GB）
    const auto vram = entry->vramUsed.window(now, m_rangeSeconds);
    std::vector<std::optional<double>> vramGb(vram.values.size());
    double vramPeak = 0.0;
    for (std::size_t i = 0; i < vram.values.size(); ++i) {
        if (vram.values.at(i).has_value()) {
            vramGb[i] = *vram.values.at(i) / (1024.0 * 1024.0 * 1024.0);
            vramPeak = std::max(vramPeak, *vramGb[i]);
        }
    }
    m_memChart->setTimeSpanSeconds(m_rangeSeconds);
    m_memChart->setUnitSuffix(QStringLiteral("GB"));
    m_memChart->setRange(0.0, std::max(1.0, vramPeak * 1.2));
    m_memChart->setSeries({Series{theme::colors().cyan, vramGb}});
}

void GpuPage::updateMemorySection(const core::GpuInfo &gpu)
{
    const bool hasTotal = gpu.vramTotalBytes.value.has_value();
    const bool hasUsed = gpu.vramUsedBytes.value.has_value();

    if (hasTotal && hasUsed) {
        m_memText->setText(QStringLiteral("%1 / %2")
                               .arg(gbText(*gpu.vramUsedBytes.value), gbText(*gpu.vramTotalBytes.value)));
    } else {
        m_memText->setText(QStringLiteral("N/A"));
    }

    if (gpu.memoryUsagePercent.value.has_value()) {
        m_memPercent->setText(QStringLiteral("%1% 已用")
                                  .arg(QString::number(*gpu.memoryUsagePercent.value, 'f', 1)));
    } else {
        m_memPercent->setText(QStringLiteral("N/A"));
    }

    m_memMeter->setValue(gpu.memoryUsagePercent);

    if (gpu.vramFreeBytes.value.has_value()) {
        m_memFree->setText(QStringLiteral("剩余 %1").arg(gbText(*gpu.vramFreeBytes.value)));
    } else {
        m_memFree->setText(QStringLiteral("剩余 N/A"));
    }
}

} // namespace pulse::ui
