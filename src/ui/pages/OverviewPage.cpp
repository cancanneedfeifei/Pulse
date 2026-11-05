#include "ui/pages/OverviewPage.h"

#include <cmath>

#include <QGridLayout>
#include <QVBoxLayout>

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

/// Phase 1B 的 DEMO 波形（固定数组，非随机）。Phase 2 接入真实数据后删除。
std::vector<Series> demoNetworkSeries()
{
    std::vector<std::optional<double>> down;
    std::vector<std::optional<double>> up;
    down.reserve(60);
    up.reserve(60);

    for (int i = 0; i < 60; ++i) {
        const double t = static_cast<double>(i) / 59.0;
        const double d = 60.0 + 35.0 * std::sin(t * 6.2831 * 2.0) + 12.0 * std::sin(t * 6.2831 * 7.0);
        const double u = 6.0 + 4.0 * std::sin(t * 6.2831 * 3.0 + 1.0);
        down.emplace_back(d > 0.0 ? d : 0.0);
        up.emplace_back(u > 0.0 ? u : 0.0);
    }

    return {
        Series{theme::colors().primary, down},
        Series{theme::colors().secondaryText, up},
    };
}

} // namespace

OverviewPage::OverviewPage(QWidget *parent)
    : Page(parent)
{
    setObjectName(QStringLiteral("overviewPage"));

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(16);

    auto *header = new PageHeader(QStringLiteral("OVERVIEW"), this);
    header->setSubtitle(QStringLiteral("System status at a glance"));
    outer->addWidget(header);

    auto *grid = new QGridLayout();
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(16);
    grid->setVerticalSpacing(16);

    m_cpu = new MetricCard(QStringLiteral("CPU"), NavId::Cpu, this);
    m_gpu = new MetricCard(QStringLiteral("GPU"), NavId::Gpu, this);
    m_memory = new MetricCard(QStringLiteral("MEMORY"), NavId::Memory, this);
    m_network = new MetricCard(QStringLiteral("NETWORK"), NavId::Network, this);
    m_storage = new MetricCard(QStringLiteral("STORAGE"), NavId::Storage, this);
    m_power = new MetricCard(QStringLiteral("POWER"), NavId::Power, this);

    m_cpu->setMinimumHeight(168);
    m_gpu->setMinimumHeight(168);
    m_memory->setMinimumHeight(168);
    m_network->setMinimumHeight(196);
    m_storage->setMinimumHeight(112);
    m_power->setMinimumHeight(112);

    grid->addWidget(m_cpu, 0, 0, 1, 2);
    grid->addWidget(m_gpu, 0, 2, 1, 2);
    grid->addWidget(m_memory, 0, 4, 1, 2);
    grid->addWidget(m_network, 1, 0, 1, 6);
    grid->addWidget(m_storage, 2, 0, 1, 3);
    grid->addWidget(m_power, 2, 3, 1, 3);

    for (int column = 0; column < 6; ++column) {
        grid->setColumnStretch(column, 1);
    }

    outer->addLayout(grid);
    outer->addStretch(1);
}

std::vector<MetricCard *> OverviewPage::cards() const
{
    return {m_cpu, m_gpu, m_memory, m_network, m_storage, m_power};
}

void OverviewPage::setSnapshot(const core::SystemSnapshot &snapshot)
{
    using core::Metric;

    // CPU
    m_cpu->setPrimary(snapshot.cpu.temperatureC, QStringLiteral("°C"), 0);
    m_cpu->setSecondaryMeter(snapshot.cpu.usagePercent);
    m_cpu->setFooter(snapshot.cpu.modelName.isEmpty() ? QStringLiteral("N/A") : snapshot.cpu.modelName);

    // GPU
    const core::GpuInfo *gpu = snapshot.gpus.empty() ? nullptr : &snapshot.gpus.front();
    if (gpu != nullptr) {
        m_gpu->setPrimary(gpu->temperatureC, QStringLiteral("°C"), 0);
        m_gpu->setSecondaryMeter(gpu->usagePercent);
        m_gpu->setFooter(gpu->name);
    } else {
        m_gpu->setPrimary(Metric<double>::unavailable(QStringLiteral("no gpu")), QString(), 0);
        m_gpu->setSecondaryText(QStringLiteral("N/A"));
        m_gpu->setFooter(QStringLiteral("N/A"));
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
    m_memory->setSecondaryMeter(snapshot.memory.usagePercent);

    // NETWORK
    if (!snapshot.network.empty()) {
        const auto &net = snapshot.network.front();
        if (net.rxBytesPerSec.value.has_value()) {
            m_network->setPrimary(Metric<double>::available(*net.rxBytesPerSec.value / (1024.0 * 1024.0)), QStringLiteral("MB/s"), 1);
        } else {
            m_network->setPrimary(Metric<double>::unavailable(), QString(), 0);
        }
        m_network->setSecondaryText(QStringLiteral("↑ %1").arg(
            net.txBytesPerSec.value.has_value() ? formatRate(*net.txBytesPerSec.value) : QStringLiteral("N/A")));
        m_network->setFooter(net.name);
        m_network->setSpark(demoNetworkSeries());
    }

    // STORAGE
    if (!snapshot.drives.empty()) {
        const auto &drive = snapshot.drives.front();
        if (drive.usedBytes.value.has_value() && drive.totalBytes.value.has_value()) {
            const double used = static_cast<double>(*drive.usedBytes.value) / (1024.0 * 1024.0 * 1024.0);
            const double total = static_cast<double>(*drive.totalBytes.value) / (1024.0 * 1024.0 * 1024.0);
            m_storage->setPrimary(Metric<double>::available(used),
                                  QStringLiteral("/ %1 GB").arg(QString::number(total, 'f', 0)), 0);
            if (total > 0.0) {
                m_storage->setSecondaryMeter(Metric<double>::available(used / total * 100.0));
            }
        }
    }

    // POWER
    if (snapshot.power.isBatteryPresent) {
        m_power->setPrimary(snapshot.power.batteryPercent, QStringLiteral("%"), 0);
        m_power->setSecondaryText(snapshot.power.isOnAcPower ? QStringLiteral("On AC") : QStringLiteral("On battery"));
    } else {
        m_power->setPrimary(Metric<double>::unavailable(), QString(), 0);
        m_power->setSecondaryText(QStringLiteral("No battery"));
    }
}

} // namespace pulse::ui


