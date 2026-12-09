#pragma once

#include <atomic>

#include <QObject>

#include "core/net/DiagnosisController.h"

class QThread;

namespace pulse::app {

/// 在独立线程里按固定顺序执行六项探测（阻塞约 10~25 秒）。
/// 每完成一项通过 progress 回报，最终回传完整报告。
class DiagnosisWorker : public QObject
{
    Q_OBJECT

public:
    DiagnosisWorker() = default;

    void requestCancel() { m_cancelled.store(true); }

public slots:
    void run();

signals:
    void itemStarted(int index);
    void itemReady(int index, const pulse::core::DiagnosisItem &item);
    void progress(int finished, int total);
    void completed(const pulse::core::DiagnosisReport &report);
    void cancelled();

private:
    std::atomic_bool m_cancelled{false};
};

class DiagnosisService final : public core::DiagnosisController
{
    Q_OBJECT

public:
    explicit DiagnosisService(QObject *parent = nullptr);
    ~DiagnosisService() override;

    void start() override;
    void cancel() override;
    bool isRunning() const override;

private:
    void handleCompleted(const core::DiagnosisReport &report);
    void handleCancelled();
    void handleThreadFinished();

    QThread *m_thread = nullptr;
    DiagnosisWorker *m_worker = nullptr;
    core::DiagnosisReport m_lastReport;
};

} // namespace pulse::app
