#pragma once

#include <QWidget>

#include "core/net/NetworkDiagnosis.h"

class QLabel;
class QToolButton;

namespace pulse::ui {

class Spinner;

/// 诊断结果中的一行：状态徽标 + 标题 + 一句话结论 + 可展开明细。
/// 纯展示控件，不含业务逻辑，也不发信号（展开由内部按钮自己处理）。
class DiagnosisRow : public QWidget
{
public:
    explicit DiagnosisRow(core::DiagnosisCheck check, QWidget *parent = nullptr);

    void setResult(const core::DiagnosisItem &item);
    void reset();

    /// 进入「正在检测」状态：右侧显示转圈动画，结论行暂时被占用。
    /// 检测结束时由 setResult()/reset() 自动收起。
    void setRunning(bool running);
    bool isRunning() const;

    QString summaryText() const;
    QString detailText() const;
    bool isDetailVisible() const;

private:
    void setStatus(core::DiagnosisStatus status);
    void refreshRowStyle();

    QLabel *m_badge = nullptr;
    QLabel *m_summary = nullptr;
    QLabel *m_detail = nullptr;
    QToolButton *m_toggle = nullptr;
    Spinner *m_spinner = nullptr;
    bool m_hasDetail = false;
    bool m_running = false;
};

} // namespace pulse::ui
