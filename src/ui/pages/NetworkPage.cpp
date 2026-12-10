#include "ui/pages/NetworkPage.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

#include <algorithm>

#include "core/format/UnitFormat.h"
#include "core/model/SystemSnapshot.h"
#include "core/net/DiagnosisController.h"
#include "core/speedtest/SpeedTestController.h"
#include "core/wifi/WifiSwitchController.h"
#include "ui/diagnosis/NetworkDiagnosisDialog.h"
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
    auto *headerActions = new QWidget(this);
    auto *headerActionsLayout = new QHBoxLayout(headerActions);
    headerActionsLayout->setContentsMargins(0, 0, 0, 0);
    headerActionsLayout->setSpacing(8);

    m_diagnosisButton = new QPushButton(QStringLiteral("网络诊断"), this);
    m_diagnosisButton->setObjectName(QStringLiteral("diagnosisButton"));
    m_diagnosisButton->setCursor(Qt::PointingHandCursor);
    m_diagnosisButton->setEnabled(false);   // 等装配点注入诊断控制器
    connect(m_diagnosisButton, &QPushButton::clicked, this, &NetworkPage::openDiagnosis);
    headerActionsLayout->addWidget(m_diagnosisButton);

    m_speedTestButton = new QPushButton(QStringLiteral("网络测速"), this);
    m_speedTestButton->setObjectName(QStringLiteral("speedTestButton"));
    m_speedTestButton->setCursor(Qt::PointingHandCursor);
    m_speedTestButton->setEnabled(false);   // 等装配点注入测速控制器
    connect(m_speedTestButton, &QPushButton::clicked, this, &NetworkPage::openSpeedTest);
    headerActionsLayout->addWidget(m_speedTestButton);

    header->setTrailing(headerActions);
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

    // ---- Wi-Fi 频段诊断 + 一键切 5GHz ----
    m_wifiPanel = new SectionPanel(QStringLiteral("Wi-Fi 频段"), this);
    m_wifiPanel->setObjectName(QStringLiteral("wifiPanel"));
    auto *wifiBody = new QWidget(m_wifiPanel);
    auto *wifiLayout = new QVBoxLayout(wifiBody);
    wifiLayout->setContentsMargins(0, 0, 0, 0);
    wifiLayout->setSpacing(8);

    m_wifiTable = new KeyValueTable(wifiBody);
    wifiLayout->addWidget(m_wifiTable);

    auto *wifiFooter = new QHBoxLayout();
    wifiFooter->setContentsMargins(0, 0, 0, 0);
    wifiFooter->setSpacing(12);
    m_wifiHint = new QLabel(wifiBody);
    m_wifiHint->setObjectName(QStringLiteral("wifiHint"));
    m_wifiHint->setWordWrap(true);
    wifiFooter->addWidget(m_wifiHint, 1);

    m_wifiSwitchButton = new QPushButton(QStringLiteral("切到 5 GHz"), wifiBody);
    m_wifiSwitchButton->setObjectName(QStringLiteral("wifiSwitchButton"));
    m_wifiSwitchButton->setCursor(Qt::PointingHandCursor);
    m_wifiSwitchButton->setEnabled(false);
    m_wifiSwitchButton->hide();
    connect(m_wifiSwitchButton, &QPushButton::clicked, this, &NetworkPage::startWifiSwitch);
    wifiFooter->addWidget(m_wifiSwitchButton, 0, Qt::AlignBottom);

    wifiLayout->addLayout(wifiFooter);
    m_wifiPanel->setContent(wifiBody);
    m_wifiPanel->hide();   // 没有无线网卡时整块隐藏
    outer->addWidget(m_wifiPanel);

    // ---- 连接状态：系统代理 + 默认网关 ----
    m_connPanel = new SectionPanel(QStringLiteral("连接状态"), this);
    m_connPanel->setObjectName(QStringLiteral("connPanel"));
    auto *connBody = new QWidget(m_connPanel);
    auto *connLayout = new QVBoxLayout(connBody);
    connLayout->setContentsMargins(0, 0, 0, 0);
    connLayout->setSpacing(8);

    m_connTable = new KeyValueTable(connBody);
    connLayout->addWidget(m_connTable);

    m_connHint = new QLabel(connBody);
    m_connHint->setObjectName(QStringLiteral("connHint"));
    m_connHint->setWordWrap(true);
    connLayout->addWidget(m_connHint);

    m_connPanel->setContent(connBody);
    outer->addWidget(m_connPanel);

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

    const core::NetworkInfo *wifi = nullptr;
    for (const auto &nic : snapshot.network) {
        if (nic.isWireless) {
            wifi = &nic;
            break;
        }
    }
    renderWifi(wifi);
    renderConnectivity(snapshot.connectivity);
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
    m_chart->setSeries({Series{theme::colors().cyan, QStringLiteral("下载"), rxKb},
                        Series{theme::colors().purple, QStringLiteral("上传"), txKb}});
}

void NetworkPage::setChartRangeSeconds(int seconds)
{
    m_rangeSeconds = seconds;
    if (m_range != nullptr) {
        m_range->setRangeSeconds(seconds);
    }
    renderChart();
}

void NetworkPage::setDiagnosisController(core::DiagnosisController *controller)
{
    m_diagnosis = controller;
    if (m_diagnosisButton != nullptr) {
        m_diagnosisButton->setEnabled(controller != nullptr);
    }
}

void NetworkPage::openDiagnosis()
{
    if (m_diagnosis == nullptr) {
        return;
    }
    if (m_diagnosisDialog == nullptr) {
        m_diagnosisDialog = new NetworkDiagnosisDialog(m_diagnosis, this);
    }
    m_diagnosisDialog->show();
    m_diagnosisDialog->raise();
    m_diagnosisDialog->activateWindow();
}

void NetworkPage::setSpeedTestController(core::SpeedTestController *controller)
{
    m_speedTest = controller;
    if (m_speedTestButton != nullptr) {
        m_speedTestButton->setEnabled(controller != nullptr);
    }
}

void NetworkPage::setWifiSwitchController(core::WifiSwitchController *controller)
{
    m_wifiSwitch = controller;
    if (controller == nullptr) {
        return;
    }

    connect(controller, &core::WifiSwitchController::finished, this,
            [this](const core::WifiSwitchResult &result) {
                m_switching = false;
                m_wifiSwitchButton->setText(QStringLiteral("切到 5 GHz"));
                m_wifiSwitchButton->setEnabled(m_wifiIs24GHz);
                m_wifiFeedback = result.message;
                m_wifiFeedbackOk = result.ok;
                setWifiHint(result.message, result.ok ? "ok" : "danger");
            });
}

void NetworkPage::startWifiSwitch()
{
    if (m_wifiSwitch == nullptr || m_switching) {
        return;
    }

    m_switching = true;
    m_wifiFeedback.clear();
    m_wifiSwitchButton->setEnabled(false);
    m_wifiSwitchButton->setText(QStringLiteral("正在切换…"));
    setWifiHint(QStringLiteral("正在切到 5 GHz：Wi-Fi 会短暂断开 2~8 秒，游戏/下载时请勿操作"), "warn");
    m_wifiSwitch->start();
}

void NetworkPage::renderWifi(const core::NetworkInfo *wifi)
{
    if (wifi == nullptr) {
        m_wifiPanel->hide();
        m_wifiIs24GHz = false;
        m_lastBand = core::WifiBand::Unknown;
        m_wifiSwitchButton->hide();
        return;
    }
    m_wifiPanel->show();

    const bool connected = !wifi->ssid.isEmpty() || wifi->band != core::WifiBand::Unknown;

    QList<QPair<QString, QString>> rows;
    rows.append({QStringLiteral("网络"), wifi->name.isEmpty() ? QStringLiteral("N/A") : wifi->name});
    rows.append({QStringLiteral("SSID"), wifi->ssid.isEmpty() ? QStringLiteral("N/A") : wifi->ssid});
    rows.append({QStringLiteral("频段"),
                 connected ? core::wifiBandName(wifi->band) : QStringLiteral("N/A")});
    rows.append({QStringLiteral("信道"),
                 wifi->channel > 0 ? QString::number(wifi->channel) : QStringLiteral("N/A")});
    rows.append({QStringLiteral("协议"),
                 wifi->radioType.isEmpty() ? QStringLiteral("N/A") : wifi->radioType});
    rows.append({QStringLiteral("协商速率"),
                 wifi->phyRxRateKbps > 0
                     ? QStringLiteral("%1 Mbps").arg(wifi->phyRxRateKbps / 1000)
                     : QStringLiteral("N/A")});
    rows.append({QStringLiteral("信号"),
                 connected ? QStringLiteral("%1 %").arg(wifi->signalQuality) : QStringLiteral("N/A")});
    m_wifiTable->setRows(rows);

    // 频段一变，说明切换已生效：清掉上一次的结果文案
    if (wifi->band != m_lastBand) {
        m_lastBand = wifi->band;
        m_wifiFeedback.clear();
    }

    m_wifiIs24GHz = connected && wifi->band == core::WifiBand::Band2_4GHz;
    m_wifiSwitchButton->setVisible(m_wifiIs24GHz || m_switching);
    m_wifiSwitchButton->setEnabled(m_wifiIs24GHz && !m_switching && m_wifiSwitch != nullptr);

    if (!m_wifiFeedback.isEmpty()) {
        setWifiHint(m_wifiFeedback, m_wifiFeedbackOk ? "ok" : "danger");
        return;
    }

    if (!connected) {
        setWifiHint(QStringLiteral("Wi-Fi 未连接"), "plain");
        return;
    }

    const QString detail =
        QStringLiteral("%1 · 信道 %2 · %3")
            .arg(core::wifiBandName(wifi->band))
            .arg(wifi->channel)
            .arg(wifi->radioType.isEmpty() ? QStringLiteral("协议 N/A") : wifi->radioType);

    if (wifi->band == core::WifiBand::Band2_4GHz) {
        setWifiHint(QStringLiteral("%1 — 2.4 GHz 易受干扰（丢包/掉速），建议切到 5 GHz").arg(detail),
                    "warn");
    } else if (core::isPreferredWifiBand(wifi->band)) {
        setWifiHint(QStringLiteral("%1 — 频段正常").arg(detail), "ok");
    } else {
        setWifiHint(QStringLiteral("%1 — 频段未知（拿不到中心频率）").arg(detail), "plain");
    }
}

void NetworkPage::setWifiHint(const QString &text, const char *level)
{
    m_wifiHint->setText(text);
    m_wifiHint->setProperty("level", QString::fromLatin1(level));
    repolishHint();
}

void NetworkPage::repolishHint()
{
    m_wifiHint->style()->unpolish(m_wifiHint);
    m_wifiHint->style()->polish(m_wifiHint);
}

void NetworkPage::renderConnectivity(const core::ConnectivityInfo &info)
{
    if (m_connTable == nullptr) {
        return;
    }

    QList<QPair<QString, QString>> rows;

    switch (info.proxyMode) {
    case core::ProxyMode::Disabled:
        rows.append({QStringLiteral("系统代理"), QStringLiteral("关闭")});
        break;
    case core::ProxyMode::Manual:
        rows.append({QStringLiteral("系统代理"),
                     QStringLiteral("开启 · %1 · %2")
                         .arg(info.proxyServer.isEmpty() ? QStringLiteral("N/A") : info.proxyServer,
                              info.proxyReachable ? QStringLiteral("可用")
                                                  : QStringLiteral("不可达"))});
        break;
    case core::ProxyMode::AutoConfig:
        rows.append({QStringLiteral("系统代理"), QStringLiteral("自动配置（PAC）")});
        break;
    }

    rows.append({QStringLiteral("默认网关"),
                 info.hasDefaultRoute
                     ? (info.gatewayAddress.isEmpty() ? QStringLiteral("N/A") : info.gatewayAddress)
                     : QStringLiteral("无")});
    m_connTable->setRows(rows);

    if (info.checkedAtMs == 0) {
        setConnHint(QStringLiteral("正在检测连接状态…"), "plain");
        return;
    }

    if (info.proxyMode == core::ProxyMode::Manual && !info.proxyReachable) {
        setConnHint(QStringLiteral("系统代理已开启但端口不可达：代理软件可能未运行。"
                                   "这会导致网页打不开、测速失败（WinHTTP 12029）。"),
                    "danger");
        return;
    }

    if (!info.hasDefaultRoute) {
        setConnHint(QStringLiteral("未检测到默认网关：本机可能没有连上任何网络。"), "danger");
        return;
    }

    if (info.proxyMode == core::ProxyMode::AutoConfig) {
        setConnHint(QStringLiteral("系统代理由 PAC 自动配置，实际可用性取决于代理服务器。"), "warn");
        return;
    }

    setConnHint(QStringLiteral("网关正常%1")
                    .arg(info.proxyMode == core::ProxyMode::Manual
                             ? QStringLiteral("，系统代理可用")
                             : QStringLiteral("，未使用系统代理")),
                "ok");
}

void NetworkPage::setConnHint(const QString &text, const char *level)
{
    if (m_connHint == nullptr) {
        return;
    }
    m_connHint->setText(text);
    m_connHint->setProperty("level", QString::fromLatin1(level));
    m_connHint->style()->unpolish(m_connHint);
    m_connHint->style()->polish(m_connHint);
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
