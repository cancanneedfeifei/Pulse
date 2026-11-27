#pragma once

#include <QString>

#include "platform/win/WifiLink.h"

namespace pulse::platform {

/// 把无线连接强制切到 5GHz/6GHz 频段。
///
/// 做法：先找到"同 SSID 且属于 5GHz/6GHz"的 BSSID，断开后带 pDesiredBssidList 重连，
/// 让驱动直接绑定到那个射频，而不是听凭它自己挑。切完再回读校验。
class WifiSwitcher
{
public:
    struct Result {
        bool ok = false;               ///< 最终是否落在 5GHz/6GHz
        bool alreadyPreferred = false; ///< 本来就在 5GHz/6GHz，未做任何操作
        WifiLinkInfo before;
        WifiLinkInfo after;
        QString message;               ///< 给 UI 直接展示的一句话
    };

    /// 阻塞调用：每次尝试 = 扫描 2.5 s + 等待断开 ≤4 s + 等待连上 ≤connectTimeoutMs。
    /// 默认 2 次尝试，最坏约 30 秒。只能在后台线程调用，不要放 UI 线程。
    static Result switchToPreferredBand(int maxAttempts = 2, int connectTimeoutMs = 8000);
};

} // namespace pulse::platform
