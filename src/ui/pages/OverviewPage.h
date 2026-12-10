#pragma once

#include <optional>
#include <vector>

#include "ui/pages/Page.h"

class QLabel;

namespace pulse::ui {

class MetricCard;

/// Overview：六张状态卡（CPU/GPU/Memory 核心卡、Network 大卡、Storage/Power 紧凑卡）。
class OverviewPage : public Page
{
    Q_OBJECT

public:
    explicit OverviewPage(QWidget *parent = nullptr);

    void setSnapshot(const core::SystemSnapshot &snapshot) override;

    /// Overview 只展示 CPU 使用率迷你趋势。
    void setHistory(const std::vector<std::optional<double>> &cpuUsage);

    /// 与 5 分钟均值的偏差（%）；nullopt 表示样本不足，卡片不显示对照。
    void setUsageReferences(const std::optional<double> &cpuDelta,
                            const std::optional<double> &gpuDelta,
                            const std::optional<double> &memoryDelta);

    std::vector<MetricCard *> cards() const;

private:
    void refreshReferences();

    MetricCard *m_cpu = nullptr;
    MetricCard *m_gpu = nullptr;
    MetricCard *m_memory = nullptr;
    MetricCard *m_network = nullptr;
    MetricCard *m_storage = nullptr;
    MetricCard *m_power = nullptr;

    std::optional<double> m_cpuDelta;
    std::optional<double> m_gpuDelta;
    std::optional<double> m_memoryDelta;
};

} // namespace pulse::ui
