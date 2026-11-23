#pragma once

#include "core/speedtest/ISpeedTestRunner.h"

namespace pulse::platform {

/// WinHTTP 测速实现。
/// 延迟/下行打国内 CDN（阿里云 npmmirror），上行打 Cloudflare 公共上传端点
/// （国内没有免费可写的公共测速端点，上行结果受国际出口限制）。
/// 端点集中在 .cpp 顶部，替换时只改一处。
class SpeedTestRunner final : public core::ISpeedTestRunner
{
public:
    core::SpeedTestReport run(const std::function<void(const core::SpeedTestProgress &)> &onProgress,
                              const std::function<bool()> &isCancelled) override;
};

} // namespace pulse::platform
