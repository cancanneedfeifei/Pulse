#pragma once

#include <QMetaType>
#include <QObject>
#include <QString>

namespace pulse::core {

/// 一次「切到 5GHz」的结果（值类型，跨线程传递）。
struct WifiSwitchResult {
    bool ok = false;               ///< 最终是否落在 5GHz/6GHz
    bool alreadyPreferred = false; ///< 本来就在 5GHz/6GHz，未做任何操作
    QString message;               ///< 直接展示给用户的一句话
};

/// UI 侧看到的频段切换控制器：start() 后在工作线程执行（阻塞 2~20 秒）。
/// 实现在 app 层，UI 只依赖本接口，不接触 wlanapi 与线程。
class WifiSwitchController : public QObject
{
    Q_OBJECT

public:
    explicit WifiSwitchController(QObject *parent = nullptr)
        : QObject(parent)
    {
    }
    ~WifiSwitchController() override = default;

    /// 开始切换；已在运行时忽略。
    virtual void start() = 0;
    virtual bool isRunning() const = 0;

signals:
    void finished(const pulse::core::WifiSwitchResult &result);
};

} // namespace pulse::core

Q_DECLARE_METATYPE(pulse::core::WifiSwitchResult)
