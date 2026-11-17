#include "ui/pages/NetworkPage.h"

#include <QHBoxLayout>
#include <QVBoxLayout>

#include <algorithm>

#include "core/format/UnitFormat.h"
#include "core/model/SystemSnapshot.h"
#include "ui/widgets/KeyValueTable.h"
#include "ui/widgets/LineChart.h"
#include "ui/widgets/MetricTile.h"
#include "ui/widgets/PageHeader.h"
#include "ui/widgets/SectionPanel.h"
#include "ui/theme/Theme.h"
#include "ui/widgets/HardwareHero.h"

namespace pulse::ui {
namespace {

constexpr double kMb = 1024.0 * 1024.0;
constexpr double kGb = 1024.0 * 1024.0 * 1024.0;

QString mb(double bytesPerSec)
{
    // 自动选择 B/s / KB/s / MB/s，避免小流量被显示成 0.0 MB/s
    return core::formatRate(bytesPerSec);
}

QString gb(quint64 bytes)
{
    return core::formatBytes(bytes, 2);
}
} // namespace

NetworkPage::NetworkPage(QWidget *parent)
    : Page(parent)
{
    setObjectName(QStringLiteral("networkPage"));

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(16);

    outer->addWidget(new PageHeader(QStringLiteral("网络"), this));

    m_hero = new HardwareHero(HardwareKind::Network, this);
    outer->addWidget(m_hero);

    m_a = new MetricTile(QStringLiteral("下载"), this);
    m_b = new MetricTile(QStringLiteral("上传"), this);
    m_c = new MetricTile(QStringLiteral("本次接收"), this);
    m_d = new MetricTile(QStringLiteral("本次发送"), this);
    auto *row = new QHBoxLayout();
    row->setSpacing(32);
    row->addWidget(m_a);
    row->addWidget(m_b);
    row->addWidget(m_c);
    row->addWidget(m_d);
    row->addStretch(1);
    outer->addLayout(row);

    m_chart = new LineChart(this);
    m_chart->setMode(ChartMode::Axis);
    m_chart->setRange(0.0, 100.0);
    m_chart->setMinimumHeight(200);

    auto *throughput = new SectionPanel(QStringLiteral("吞吐量（KB/s · 最近 60 秒）"), this);
    throughput->setContent(m_chart);
    outer->addWidget(throughput);

    auto *panel = new SectionPanel(QStringLiteral("网卡（仅物理）"), this);
    m_table = new KeyValueTable(this);
    panel->setContent(m_table);
    outer->addWidget(panel);
    outer->addStretch(1);
}

void NetworkPage::setSnapshot(const core::SystemSnapshot &snapshot)
{
    m_table->clear();
    if (snapshot.network.empty()) {
        m_hero->setSummary(QStringLiteral("未检测到已连接网卡"), QStringLiteral("网络接口结构示意"));
    } else {
        const auto &nic = snapshot.network.front();
        m_hero->setSummary(nic.name.isEmpty() ? QStringLiteral("网卡名称 N/A") : nic.name,
                           QStringLiteral("%1 · %2").arg(nic.type.isEmpty() ? QStringLiteral("类型 N/A") : nic.type,
                                                         nic.isUp ? QStringLiteral("已连接") : QStringLiteral("未连接")));
    }
    m_hero->setActivity(core::Metric<double>::unavailable());

    double rxSum = 0.0;
    double txSum = 0.0;
    quint64 rxSession = 0;
    quint64 txSession = 0;
    int withRates = 0;

    for (const auto &nic : snapshot.network) {
        const QString link = nic.linkSpeedBps > 0
                                 ? QStringLiteral("%1 Gbps").arg(QString::number(static_cast<double>(nic.linkSpeedBps) / 1e9, 'f', 1))
                                 : QStringLiteral("链路 N/A");
        const QString rx = nic.rxBytesPerSec.value.has_value() ? mb(*nic.rxBytesPerSec.value) : QStringLiteral("N/A");
        const QString tx = nic.txBytesPerSec.value.has_value() ? mb(*nic.txBytesPerSec.value) : QStringLiteral("N/A");
        const QString session = QStringLiteral("Σ %1 / %2")
                                    .arg(gb(nic.totalRxBytes.value.value_or(0)),
                                         gb(nic.totalTxBytes.value.value_or(0)));

        m_table->addRow(QStringLiteral("%1 · %2").arg(nic.name, nic.type),
                        QStringLiteral("↓ %1 · ↑ %2 · %3 · %4").arg(rx, tx, session, link));

        if (nic.rxBytesPerSec.value.has_value()) {
            rxSum += *nic.rxBytesPerSec.value;
            ++withRates;
        }
        if (nic.txBytesPerSec.value.has_value()) {
            txSum += *nic.txBytesPerSec.value;
        }
        rxSession += nic.totalRxBytes.value.value_or(0);
        txSession += nic.totalTxBytes.value.value_or(0);
    }

    if (snapshot.network.empty()) {
        m_table->addRow(QStringLiteral("网卡"), QStringLiteral("无已连接的物理网卡"));
    }

    if (withRates > 0) {
        const auto rxPart = core::splitRate(rxSum);
        const auto txPart = core::splitRate(txSum);
        m_a->setValue(core::Metric<double>::available(rxPart.value), rxPart.unit, rxPart.decimals);
        m_b->setValue(core::Metric<double>::available(txPart.value), txPart.unit, txPart.decimals);
    } else {
        m_a->setValue(core::Metric<double>::unavailable(QStringLiteral("暂无速率（首帧）")), QString(), 0);
        m_b->setValue(core::Metric<double>::unavailable(QStringLiteral("暂无速率（首帧）")), QString(), 0);
    }

    const auto rxTotal = core::splitBytes(rxSession);
    const auto txTotal = core::splitBytes(txSession);
    m_c->setValue(core::Metric<double>::available(rxTotal.value), rxTotal.unit, rxTotal.decimals);
    m_d->setValue(core::Metric<double>::available(txTotal.value), txTotal.unit, txTotal.decimals);
    // 曲线由 setHistory 维护，避免每帧清空
}

void NetworkPage::setHistory(const std::vector<std::optional<double>> &rx,
                             const std::vector<std::optional<double>> &tx)
{
    constexpr size_t kMaxPoints = 60;   // 1 Hz 采样 → 约 60 秒

    const auto tailOf = [](const std::vector<std::optional<double>> &src) {
        if (src.size() <= kMaxPoints) {
            return src;
        }
        return std::vector<std::optional<double>>(src.end() - kMaxPoints, src.end());
    };

    const auto rxTail = tailOf(rx);
    const auto txTail = tailOf(tx);
    if (rxTail.size() < 2 && txTail.size() < 2) {
        // 曲线由 setHistory 维护，避免每帧清空
        return;
    }

    std::vector<std::optional<double>> rxKb(rxTail.size());
    std::vector<std::optional<double>> txKb(txTail.size());
    double peak = 0.0;

    for (size_t i = 0; i < rxTail.size(); ++i) {
        if (rxTail[i].has_value()) {
            rxKb[i] = *rxTail[i] / 1024.0;   // KB/s
            peak = std::max(peak, *rxKb[i]);
        }
    }
    for (size_t i = 0; i < txTail.size(); ++i) {
        if (txTail[i].has_value()) {
            txKb[i] = *txTail[i] / 1024.0;
            peak = std::max(peak, *txKb[i]);
        }
    }

    // 纵轴留 20% 余量，且至少 1 KB/s，避免全零时压扁
    m_chart->setRange(0.0, std::max(1.0, peak * 1.2));
    m_chart->setSeries({Series{theme::colors().cyan, rxKb}, Series{theme::colors().purple, txKb}});
}

} // namespace pulse::ui
