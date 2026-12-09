#pragma once

#include <QDialog>
#include <QStringList>
#include <QVector>

#include "core/net/NetworkDiagnosis.h"

class QLabel;
class QPushButton;

namespace pulse::core {
class DiagnosisController;
}

namespace pulse::ui {

class BarMeter;
class DiagnosisRow;

/// 手动网络诊断对话框：六项检查逐条展示，可随时取消。
/// 结果只在窗口内展示，不落盘、不复制（用户明确要求）。
class NetworkDiagnosisDialog : public QDialog
{
    Q_OBJECT

public:
    explicit NetworkDiagnosisDialog(core::DiagnosisController *controller, QWidget *parent = nullptr);

    int rowCount() const;
    QString rowSummary(int index) const;
    QString statusText() const;
    QString actionText() const;

private slots:
    void startOrCancel();
    void applyItemStarted(int index);
    void applyItem(int index, const core::DiagnosisItem &item);
    void applyProgress(int finished, int total);
    void applyReport(const core::DiagnosisReport &report);
    void applyCancelled();

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void resetRows();
    void setRunning(bool running);

    core::DiagnosisController *m_controller = nullptr;
    QVector<DiagnosisRow *> m_rows;
    QStringList m_rowTitles;
    QLabel *m_status = nullptr;
    BarMeter *m_progress = nullptr;
    QPushButton *m_action = nullptr;
    bool m_running = false;
};

} // namespace pulse::ui
