#pragma once

#include <QObject>

#include "core/speedtest/SpeedTestTypes.h"

namespace pulse::core {

/// UI 侧看到的测速控制器：开始 / 取消 + 进度与结果信号。
/// 实现在 app 层（app 负责建工作线程），UI 只依赖本接口，不接触 WinHTTP 与线程。
class SpeedTestController : public QObject
{
    Q_OBJECT

public:
    explicit SpeedTestController(QObject *parent = nullptr)
        : QObject(parent)
    {
    }
    ~SpeedTestController() override = default;

    /// 开始一次测速；已在运行时忽略。
    virtual void start() = 0;
    /// 请求取消；当前阶段结束点返回。
    virtual void cancel() = 0;
    virtual bool isRunning() const = 0;

signals:
    void progress(const pulse::core::SpeedTestProgress &progress);
    void finished(const pulse::core::SpeedTestReport &report);
};

} // namespace pulse::core
