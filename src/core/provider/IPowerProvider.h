#pragma once

#include <QString>

#include "core/model/SystemSnapshot.h"

namespace pulse::core {

/// 电源采集契约。实现内部处理多电池聚合与节流。
class IPowerProvider
{
public:
    virtual ~IPowerProvider() = default;

    virtual bool initialize(QString *error) = 0;
    virtual void sample(PowerInfo &out) = 0;
    virtual QString name() const = 0;
};

} // namespace pulse::core