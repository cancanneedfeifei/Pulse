#pragma once

#include <memory>

#include "core/provider/INetworkProvider.h"

namespace pulse::platform {

/// Windows 网络采集：GetIfTable2 枚举物理网卡，速率由字节差推算，会话累计由内部维护。
class NetworkProvider final : public core::INetworkProvider
{
public:
    NetworkProvider();
    ~NetworkProvider() override;

    bool initialize(QString *error) override;
    void sample(std::vector<core::NetworkInfo> &out) override;
    QString name() const override;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace pulse::platform