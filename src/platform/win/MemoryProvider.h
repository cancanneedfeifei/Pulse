#pragma once

#include "core/provider/IMemoryProvider.h"

namespace pulse::platform {

/// Windows 内存采集：GlobalMemoryStatusEx。
class MemoryProvider final : public core::IMemoryProvider
{
public:
    MemoryProvider() = default;
    ~MemoryProvider() override = default;

    bool initialize(QString *error) override;
    void sample(core::MemoryInfo &out) override;
    QString name() const override;
};

} // namespace pulse::platform