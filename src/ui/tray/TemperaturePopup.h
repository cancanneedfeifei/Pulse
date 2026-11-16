#pragma once

#include <QWidget>

#include "core/model/SystemSnapshot.h"

class QLabel;
class QHideEvent;
class QShowEvent;
class QTimer;

namespace pulse::ui {

/// 非激活托盘温度卡片，只呈现最近一次系统快照中的 CPU/GPU 温度。
class TemperaturePopup final : public QWidget
{
    Q_OBJECT

public:
    explicit TemperaturePopup(QWidget *parent = nullptr);

    void setSnapshot(const core::SystemSnapshot &snapshot);

protected:
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    void refreshValues();

    QLabel *m_cpuValue = nullptr;
    QLabel *m_cpuStatus = nullptr;
    QLabel *m_gpuValue = nullptr;
    QLabel *m_gpuStatus = nullptr;
    QTimer *m_freshnessTimer = nullptr;
    core::Metric<double> m_cpuTemperature;
    core::Metric<double> m_gpuTemperature;
    qint64 m_snapshotTimestampMs = 0;
};

} // namespace pulse::ui
