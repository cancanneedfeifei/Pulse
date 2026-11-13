#pragma once

#include <vector>

#include <QString>

#include "core/model/SystemSnapshot.h"

namespace pulse::core {

/// 网络采集契约。实现内部维护"本程序会话累计"。
class INetworkProvider
{
public:
    virtual ~INetworkProvider() = default;

    virtual bool initialize(QString *error) = 0;
    virtual void sample(std::vector<NetworkInfo> &out) = 0;
    virtual QString name() const = 0;
};

} // namespace pulse::core