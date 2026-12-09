#pragma once

#include <QObject>

#include "core/net/NetworkDiagnosis.h"

namespace pulse::core {

/// 手动网络诊断的控制器接口（实现位于 app 层，UI 只依赖本接口）。
class DiagnosisController : public QObject
{
    Q_OBJECT

public:
    explicit DiagnosisController(QObject *parent = nullptr) : QObject(parent) {}
    ~DiagnosisController() override = default;

    virtual void start() = 0;
    virtual void cancel() = 0;
    virtual bool isRunning() const = 0;

signals:
    /// 某一项开始检测时立即发出（index 与 DiagnosisCheck 顺序一致），UI 用它显示转圈动画。
    void itemStarted(int index);
    /// 单项检查完成时立即发出，UI 可以边跑边填行（index 与 DiagnosisCheck 顺序一致）。
    void itemReady(int index, const pulse::core::DiagnosisItem &item);
    void progress(int finished, int total);
    void finished(const pulse::core::DiagnosisReport &report);
    void cancelled();
};

} // namespace pulse::core
