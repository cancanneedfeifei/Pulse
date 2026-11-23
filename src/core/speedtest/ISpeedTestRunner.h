#pragma once

#include <functional>

#include "core/speedtest/SpeedTestTypes.h"

namespace pulse::core {

/// 测速执行器契约：实现在 pulse_platform（WinHTTP），由 app 层放进工作线程。
/// run() 是阻塞调用，只允许在工作线程执行。
class ISpeedTestRunner
{
public:
    virtual ~ISpeedTestRunner() = default;

    /// 依次执行 延迟 → 下行 → 上行；isCancelled() 返回 true 时尽快返回（报告 isCancelled=true）。
    /// onProgress 在调用线程回调，频率由实现限制（约 10 Hz）。
    virtual SpeedTestReport run(const std::function<void(const SpeedTestProgress &)> &onProgress,
                                const std::function<bool()> &isCancelled) = 0;
};

} // namespace pulse::core
