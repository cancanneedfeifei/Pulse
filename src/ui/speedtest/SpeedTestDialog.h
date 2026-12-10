#pragma once

#include <deque>

#include <QDialog>

#include "core/speedtest/SpeedTestTypes.h"

class QLabel;
class QPushButton;

namespace pulse::core {
class SpeedTestController;
}

namespace pulse::ui {

class BarMeter;
class MetricTile;

/// 网络测速小窗口：延迟 / 下行 / 上行 + 进度。
/// 关闭窗口会取消进行中的测速；测速本身在工作线程，UI 不阻塞。
class SpeedTestDialog final : public QDialog
{
    Q_OBJECT

public:
    explicit SpeedTestDialog(core::SpeedTestController *controller, QWidget *parent = nullptr);

    // 供测试断言
    QString latencyText() const;
    QString downloadText() const;
    QString parallelText() const;
    QString uploadText() const;
    QString statusText() const;
    QString liveText() const;
    QString actionText() const;
    QString historyText() const;
    bool isRunning() const { return m_running; }

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void startOrStop();
    void applyProgress(const core::SpeedTestProgress &progress);
    void applyReport(const core::SpeedTestReport &report);
    void setRunning(bool running);
    void resetResults();
    void appendHistory(const core::SpeedTestReport &report);
    void refreshHistoryLabel();

    core::SpeedTestController *m_controller = nullptr;
    MetricTile *m_latency = nullptr;
    MetricTile *m_download = nullptr;
    MetricTile *m_parallel = nullptr;
    MetricTile *m_upload = nullptr;
    BarMeter *m_progress = nullptr;
    QLabel *m_status = nullptr;
    QLabel *m_live = nullptr;
    QLabel *m_server = nullptr;
    QLabel *m_history = nullptr;
    QPushButton *m_action = nullptr;
    std::deque<QString> m_recentLines;   ///< 本次会话最近 5 次结果（已格式化）
    bool m_running = false;
};

} // namespace pulse::ui
