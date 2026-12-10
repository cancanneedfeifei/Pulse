#include "ui/pages/OverviewPage.h"

#include <cmath>

#include <QGridLayout>
#include <QVBoxLayout>

#include "core/format/UnitFormat.h"
#include "core/model/SystemSnapshot.h"
#include "ui/NavId.h"
#include "ui/widgets/MetricCard.h"
#include "ui/theme/Theme.h"
#include "ui/widgets/PageHeader.h"

namespace pulse::ui {
namespace {

QString formatRate(double bytesPerSecond)
{
    const double mb = bytesPerSecond / (1024.0 * 1024.0);
    return QStringLiteral("%1 MB/s").arg(QString::number(mb, 'f', mb >= 100 ? 0 : 1));
}

/// "较 5 分钟均值 ↑ 12%"；跌幅大于 25% 用警示色，避免把正常波动标成异常。
QString referenceText(const std::optional<double> &delta)
{
    if (!delta.has_value()) {
        return QString();
    }
    if (std::fabs(*delta) < 0.5) {
        return QStringLiteral("与 5 分钟均值持平");
    }
    return QStringLiteral("较 5 分钟均值 %1 %2%")
        .arg(*delta > 0 ? QStringLiteral("↑") : QStringLiteral("↓"),
             QString::number(std::fabs(*delta), 'f', 0));
}

bool referenceIsWarn(const std::optional<double> &delta)
{
    return delta.has_value() && std::fabs(*delta) >= 25.0;
}

} // namespace

OverviewPage::OverviewPage(QWidget *parent)
    : Page(parent)
{
    setObjectName(QStringLiteral("overviewPage"));

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(16);

    auto *header = new PageHeader(QStringLiteral("总览"), this);
    header->setSubtitle(QStringLiteral("系统状态一览"));
    outer->addWidget(header);

    auto *grid = new QGridLayout();
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(16);
    grid->setVerticalSpacing(16);

    m_cpu = new MetricCard(QStringLiteral("CPU"), NavId::Cpu, this);
    m_gpu = new MetricCard(QStringLiteral("GPU"), NavId::Gpu, this);
    m_memory = new MetricCard(QStringLiteral("内存"), NavId::Memory, this);
    m_network = new MetricCard(QStringLiteral("网络"), NavId::Network, this);
    m_storage = new MetricCard(QStringLiteral("存储"), NavId::Storage, this);
    m_power = new MetricCard(QStringLiteral("电源"), NavId::Power, this);

    for (auto *card : cards()) {
        card->setMinimumHeight(200);
        card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

    grid->addWidget(m_cpu, 0, 0);
    grid->addWidget(m_gpu, 0, 1);
    grid->addWidget(m_memory, 0, 2);
    grid->addWidget(m_network, 1, 0);
    grid->addWidget(m_storage, 1, 1);
    grid->addWidget(m_power, 1, 2);

    for (int column = 0; column < 3; ++column) {
        grid->setColumnStretch(column, 1);
    }
    grid->setRowStretch(0, 1);
    grid->setRowStretch(1, 1);

    outer->addLayout(grid, 1);
}

std::vector<MetricCard *> OverviewPage::cards() const
{
    return {m_cpu, m_gpu, m_memory, m_network, m_storage, m_power};
}

void OverviewPage::setSnapshot(const core::SystemSnapshot &snapshot)
{
    using core::Metric;

    // CPU：温度优先，Phase 2 无温度来源时回落到使用率
    // 主值固定为使用率：ACPI 热区温度语义不等于 CPU 温度，不能当作 CPU 主值展示
    m_cpu->setPrimary(snapshot.cpu.usagePercent, QStringLiteral("%"), 0);
    m_cpu->setActivity(snapshot.cpu.usagePercent);
    m_cpu->setSecondaryMeterVisible(false);
    if (snapshot.cpu.temperatureC.value.has_value()) {
        m_cpu->setSecondaryText(
            QStringLiteral("ACPI 热区 %1 °C").arg(QString::number(*snapshot.cpu.temperatureC.value, 'f', 0)));
    } else {
        m_cpu->setSecondaryText(QString());
    }
    m_cpu->setFooter(snapshot.cpu.modelName.isEmpty() ? QStringLiteral("N/A") : snapshot.cpu.modelName);

    // GPU
    const core::GpuInfo *gpu = nullptr;
    for (const auto &candidate : snapshot.gpus) {
        if (candidate.isPrimary) {
            gpu = &candidate;
            break;
        }
    }
    if (gpu == nullptr && !snapshot.gpus.empty()) {
        gpu = &snapshot.gpus.front();
    }

    if (gpu != nullptr) {
        m_gpu->setActivity(gpu->usagePercent);
        // 主值优先温度（NVML），没有温度再退回使用率，最后退回显存
        if (gpu->temperatureC.value.has_value()) {
            m_gpu->setPrimary(gpu->temperatureC, QStringLiteral("°C"), 0);
        } else if (gpu->usagePercent.value.has_value()) {
            m_gpu->setPrimary(gpu->usagePercent, QStringLiteral("%"), 0);
        } else {
            m_gpu->setPrimary(core::Metric<double>::unavailable(QStringLiteral("无 GPU 数据")), QString(), 0);
        }
        m_gpu->setSecondaryMeterVisible(false);

        if (gpu->usagePercent.value.has_value()) {
            m_gpu->setSecondaryText(QStringLiteral("%1% · %2")
                                        .arg(QString::number(*gpu->usagePercent.value, 'f', 0), gpu->vendor));
        } else {
            m_gpu->setSecondaryText(gpu->vendor);
        }
        m_gpu->setFooter(gpu->name);
    } else {
        m_gpu->setActivity(core::Metric<double>::unavailable(QStringLiteral("无 GPU")));
        m_gpu->setPrimary(core::Metric<double>::unavailable(QStringLiteral("无 GPU")), QString(), 0);
        m_gpu->setSecondaryText(QString());
        m_gpu->setFooter(QStringLiteral("未检测到"));
        m_gpu->setSecondaryMeterVisible(false);
    }

    // MEMORY
    if (snapshot.memory.usedBytes.value.has_value() && snapshot.memory.totalBytes > 0) {
        const double used = static_cast<double>(*snapshot.memory.usedBytes.value) / (1024.0 * 1024.0 * 1024.0);
        const double total = static_cast<double>(snapshot.memory.totalBytes) / (1024.0 * 1024.0 * 1024.0);
        m_memory->setPrimary(Metric<double>::available(used),
                             QStringLiteral("/ %1 GB").arg(QString::number(total, 'f', 1)), 1);
    } else {
        m_memory->setPrimary(Metric<double>::unavailable(), QString(), 0);
    }
    m_memory->setActivity(snapshot.memory.usagePercent);
    m_memory->setSecondaryMeterVisible(true);
    m_memory->setSecondaryMeter(snapshot.memory.usagePercent);

    // NETWORK
    if (!snapshot.network.empty()) {
        const auto &net = snapshot.network.front();
        if (net.rxBytesPerSec.value.has_value()) {
            const auto rxPart = core::splitRate(*net.rxBytesPerSec.value);
            m_network->setPrimary(Metric<double>::available(rxPart.value), rxPart.unit, rxPart.decimals);
        } else {
            m_network->setPrimary(Metric<double>::unavailable(), QString(), 0);
        }
        m_network->setSecondaryText(QStringLiteral("↑ %1").arg(
            net.txBytesPerSec.value.has_value() ? formatRate(*net.txBytesPerSec.value) : QStringLiteral("N/A")));
        m_network->setFooter(net.name);
        m_network->setSpark({});
        m_network->setActivity(core::Metric<double>::unavailable());
    } else {
        m_network->setPrimary(core::Metric<double>::unavailable(), QString(), 0);
        m_network->setSecondaryText(QStringLiteral("↓ N/A · ↑ N/A"));
        m_network->setFooter(QStringLiteral("未检测到已连接网卡"));
        m_network->setActivity(core::Metric<double>::unavailable());
    }

    // STORAGE：总容量按物理盘合计；已用只计完全归属单盘的卷；存在跨盘卷 → 已用 N/A
    quint64 diskTotalBytes = 0;
    bool hasDiskTotal = false;
    for (const auto &disk : snapshot.physicalDisks) {
        if (disk.totalBytes > 0) {
            diskTotalBytes += disk.totalBytes;
            hasDiskTotal = true;
        }
    }

    bool hasSpannedVolume = false;
    quint64 usedBytes = 0;
    for (const auto &volume : snapshot.volumes) {
        if (volume.diskIndices.size() > 1) {
            hasSpannedVolume = true;
            continue;
        }
        if (volume.totalBytes > 0) {
            usedBytes += volume.totalBytes - qMin(volume.freeBytes, volume.totalBytes);
        }
    }

    if (hasDiskTotal && !hasSpannedVolume) {
        const double used = static_cast<double>(usedBytes) / (1024.0 * 1024.0 * 1024.0);
        const double total = static_cast<double>(diskTotalBytes) / (1024.0 * 1024.0 * 1024.0);
        m_storage->setPrimary(Metric<double>::available(used),
                              QStringLiteral("/ %1 GB").arg(QString::number(total, 'f', 0)), 0);
        m_storage->setSecondaryMeterVisible(true);
        m_storage->setActivity(Metric<double>::available(used / total * 100.0));
        if (total > 0.0) {
            m_storage->setSecondaryMeter(Metric<double>::available(used / total * 100.0));
        }
        m_storage->setSecondaryText(QString());
    } else if (hasDiskTotal) {
        m_storage->setPrimary(Metric<double>::unavailable(
                                  QStringLiteral("跨盘卷：无法确定完整已用容量")), QString(), 0);
        m_storage->setSecondaryMeterVisible(false);
        m_storage->setActivity(Metric<double>::unavailable());
        m_storage->setSecondaryText(QStringLiteral("总计 %1 GB")
                                        .arg(QString::number(static_cast<double>(diskTotalBytes) / (1024.0 * 1024.0 * 1024.0), 'f', 0)));
    } else {
        m_storage->setPrimary(Metric<double>::unavailable(QStringLiteral("无磁盘容量")), QString(), 0);
        m_storage->setSecondaryMeterVisible(false);
        m_storage->setActivity(Metric<double>::unavailable());
        m_storage->setSecondaryText(QString());
    }

    // POWER
    if (snapshot.power.isBatteryPresent) {
        m_power->setPrimary(snapshot.power.batteryPercent, QStringLiteral("%"), 0);
        m_power->setActivity(snapshot.power.batteryPercent);
        QString state;
        switch (snapshot.power.chargeState) {
        case core::ChargeState::Charging: state = QStringLiteral("充电中"); break;
        case core::ChargeState::Discharging: state = QStringLiteral("电池供电"); break;
        case core::ChargeState::Full: state = QStringLiteral("已充满"); break;
        case core::ChargeState::NotCharging: state = QStringLiteral("交流电源"); break;
        case core::ChargeState::Unknown: break;
        }
        if (state.isEmpty()) {
            state = snapshot.power.isOnAcPower ? QStringLiteral("交流电源") : QStringLiteral("电池");
        }
        if (snapshot.power.batteryHealthPercent.value.has_value()) {
            state += QStringLiteral(" · 健康度 %1%")
                         .arg(QString::number(*snapshot.power.batteryHealthPercent.value, 'f', 0));
        }
        m_power->setSecondaryText(state);
    } else {
        m_power->setActivity(Metric<double>::unavailable());
        m_power->setPrimary(Metric<double>::unavailable(QStringLiteral("未检测到电池")),
                            QString(), 0);
        m_power->setSecondaryText(QStringLiteral("无电池"));
    }
}

void OverviewPage::setHistory(const std::vector<std::optional<double>> &cpuUsage)
{
    if (cpuUsage.size() < 2) {
        m_cpu->setSpark({});
        return;
    }
    m_cpu->setSpark({Series{theme::colors().primary, QStringLiteral("使用率"), cpuUsage}});
}

void OverviewPage::setUsageReferences(const std::optional<double> &cpuDelta,
                                      const std::optional<double> &gpuDelta,
                                      const std::optional<double> &memoryDelta)
{
    m_cpuDelta = cpuDelta;
    m_gpuDelta = gpuDelta;
    m_memoryDelta = memoryDelta;
    refreshReferences();
}

void OverviewPage::refreshReferences()
{
    m_cpu->setReference(referenceText(m_cpuDelta), referenceIsWarn(m_cpuDelta));
    m_gpu->setReference(referenceText(m_gpuDelta), referenceIsWarn(m_gpuDelta));
    m_memory->setReference(referenceText(m_memoryDelta), referenceIsWarn(m_memoryDelta));
}

} // namespace pulse::ui




