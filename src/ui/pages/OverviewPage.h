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

    std::vector<MetricCard *> cards() const;

private:
    MetricCard *m_cpu = nullptr;
    MetricCard *m_gpu = nullptr;
    MetricCard *m_memory = nullptr;
    MetricCard *m_network = nullptr;
    MetricCard *m_storage = nullptr;
    MetricCard *m_power = nullptr;
};

} // namespace pulse::ui
