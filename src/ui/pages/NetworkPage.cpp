#include "ui/pages/NetworkPage.h"

#include <QHBoxLayout>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>

#include "core/format/UnitFormat.h"
#include "core/model/SystemSnapshot.h"
#include "core/speedtest/SpeedTestController.h"
#include "ui/speedtest/SpeedTestDialog.h"
#include "ui/widgets/KeyValueTable.h"
#include "ui/widgets/LineChart.h"
#include "ui/widgets/MetricTile.h"
#include "ui/widgets/PageHeader.h"
#include "ui/widgets/SectionPanel.h"
#include "ui/theme/Theme.h"
#include "ui/widgets/HardwareHero.h"
#include "ui/widgets/RangeSelector.h"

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

    auto *header = new PageHeader(QStringLiteral("网络"), this);
    m_speedTestButton = new QPushButton(QStringLiteral("网络测速"), this);
    m_speedTestButton->setObjectName(QStringLiteral("speedTestButton"));
    m_speedTestButton->setCursor(Qt::PointingHandCursor);
    m_speedTestButton->setEnabled(false);   // 等装配点注入测速控制器
    connect(m_speedTestButton, &QPushButton::clicked, this, &NetworkPage::openSpeedTest);
    header->setTrailing(m_speedTestButton);
    outer->addWidget(header);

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

    m_range = new RangeSelector(this);
    connect(m_range, &RangeSelector::rangeChanged, this, [this](int seconds) {
        m_rangeSeconds = seconds;
        renderChart();
    });
    outer->addWidget(m_range);

    auto *throughput = new SectionPanel(QStringLiteral("吞吐量"), this);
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

void NetworkPage::applyHistory(const core::HistorySnapshot &history)
{
    m_history = history;
    renderChart();
}

void NetworkPage::renderChart()
{
    constexpr double kKb = 1024.0;

    if (m_history.netRx.isEmpty()) {
        m_chart->setTimeSpanSeconds(m_rangeSeconds);
        m_chart->setUnitSuffix(QStringLiteral("KB/s"));
        m_chart->setSeries({});
        return;
    }

    const qint64 now = m_history.netRx.timestampsMs.back();
    const auto rx = m_history.netRx.window(now, static_cast<qint64>(m_rangeSeconds) * 1000);
    const auto tx = m_history.netTx.window(now, static_cast<qint64>(m_rangeSeconds) * 1000);

    std::vector<std::optional<double>> rxKb(rx.values.size());
    std::vector<std::optional<double>> txKb(tx.values.size());
    double peak = 0.0;

    for (std::size_t i = 0; i < rx.values.size(); ++i) {
        if (rx.values.at(i).has_value()) {
            rxKb[i] = *rx.values.at(i) / kKb;
            peak = std::max(peak, *rxKb[i]);
        }
    }
    for (std::size_t i = 0; i < tx.values.size(); ++i) {
        if (tx.values.at(i).has_value()) {
            txKb[i] = *tx.values.at(i) / kKb;
            peak = std::max(peak, *txKb[i]);
        }
    }

    m_chart->setTimeSpanSeconds(m_rangeSeconds);
    m_chart->setUnitSuffix(QStringLiteral("KB/s"));
    m_chart->setRange(0.0, std::max(1.0, peak * 1.2));
    m_chart->setSeries({Series{theme::colors().cyan, rxKb}, Series{theme::colors().purple, txKb}});
}

void NetworkPage::setChartRangeSeconds(int seconds)
{
    m_rangeSeconds = seconds;
    if (m_range != nullptr) {
        m_range->setRangeSeconds(seconds);
    }
    renderChart();
}

void NetworkPage::setSpeedTestController(core::SpeedTestController *controller)
{
    m_speedTest = controller;
    if (m_speedTestButton != nullptr) {
        m_speedTestButton->setEnabled(controller != nullptr);
    }
}

void NetworkPage::openSpeedTest()
{
    if (m_speedTest == nullptr) {
        return;
    }
    if (m_speedTestDialog == nullptr) {
        m_speedTestDialog = new SpeedTestDialog(m_speedTest, this);
    }
    m_speedTestDialog->show();
    m_speedTestDialog->raise();
    m_speedTestDialog->activateWindow();
}

} // namespace pulse::ui
