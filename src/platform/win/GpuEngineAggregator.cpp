#include "platform/win/GpuEngineAggregator.h"

#include <algorithm>
#include <map>

#include <QRegularExpression>
#include <QStringList>

namespace pulse::platform {
namespace {

const QRegularExpression &instancePattern()
{
    static const QRegularExpression pattern(QStringLiteral(
        "^pid_(\\d+)_luid_0x([0-9a-fA-F]{8})_0x([0-9a-fA-F]{8})_phys_(\\d+)"
        "_eng_(\\d+)_engtype_(\\w+)$"));
    return pattern;
}

} // namespace

bool parseGpuEngineInstance(const QString &instanceName, GpuEngineSample *out)
{
    if (out == nullptr) {
        return false;
    }

    const auto match = instancePattern().match(instanceName);
    if (!match.hasMatch()) {
        return false;
    }

    bool ok = false;
    const quint32 pid = match.captured(1).toUInt(&ok);
    if (!ok) {
        return false;
    }
    const quint32 luidHigh = match.captured(2).toUInt(&ok, 16);
    if (!ok) {
        return false;
    }
    const quint32 luidLow = match.captured(3).toUInt(&ok, 16);
    if (!ok) {
        return false;
    }
    const quint32 phys = match.captured(4).toUInt(&ok);
    if (!ok) {
        return false;
    }
    const int engineIndex = match.captured(5).toInt(&ok);
    if (!ok) {
        return false;
    }

    out->pid = pid;
    out->luidHigh = luidHigh;
    out->luidLow = luidLow;
    out->phys = phys;
    out->engineIndex = engineIndex;
    out->engineType = match.captured(6);
    return true;
}

std::optional<double> aggregateGpuUsage(const std::vector<GpuEngineSample> &samples,
                                        quint32 luidLow,
                                        quint32 luidHigh)
{
    // engineType -> 该类型下所有进程之和
    std::map<QString, double> perEngineType;
    bool found = false;

    for (const auto &sample : samples) {
        if (sample.luidLow != luidLow || sample.luidHigh != luidHigh) {
            continue;
        }
        if (sample.utilization < 0.0) {
            continue; // 无效样本直接丢弃，不参与聚合
        }
        perEngineType[sample.engineType] += sample.utilization;
        found = true;
    }

    if (!found || perEngineType.empty()) {
        return std::nullopt;
    }

    double worstEngine = 0.0;
    for (const auto &entry : perEngineType) {
        worstEngine = std::max(worstEngine, entry.second);
    }

    return std::min(worstEngine, 100.0);
}

} // namespace pulse::platform