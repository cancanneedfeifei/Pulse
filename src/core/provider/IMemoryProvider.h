#pragma once

#include <QString>

namespace pulse::core {

struct MemoryInfo;

/// 内存采集契约。实现位于 pulse_platform。
class IMemoryProvider
{
public:
    virtual ~IMemoryProvider() = default;

    virtual bool initialize(QString *error) = 0;
    virtual void sample(MemoryInfo &out) = 0;
    virtual QString name() const = 0;
};

} // namespace pulse::core