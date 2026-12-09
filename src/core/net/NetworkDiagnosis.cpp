#include "core/net/NetworkDiagnosis.h"

#include "core/format/UnitFormat.h"

namespace pulse::core {
namespace {

constexpr double kBackgroundWarnBytesPerSec = 1024.0 * 1024.0;   // 1 MB/s
constexpr quint32 kWlanWeakSignalPercent = 60;
constexpr double kWlanWarnLossPercent = 2.0;
constexpr int kWlanWarnRttSpreadMs = 50;
constexpr int kWlanWarnSameChannelAps = 5;
constexpr int kDnsWarnAvgMs = 300;
QString percentText(double value)
{
    return QStringLiteral("%1%").arg(QString::number(value, 'f', value < 10.0 ? 1 : 0));
}

// 亚毫秒的解析耗时取整会显示成 0 ms，读起来像没测；统一显示「小于 1」。
QString latencyText(int ms)
{
    return ms <= 0 ? QStringLiteral("小于 1") : QString::number(ms);
}

}  // namespace

QString diagnosisCheckTitle(DiagnosisCheck check)
{
    switch (check) {
    case DiagnosisCheck::Connectivity: return QStringLiteral("网络连接");
    case DiagnosisCheck::WlanQuality: return QStringLiteral("WLAN 质量");
    case DiagnosisCheck::Protocol: return QStringLiteral("网络协议");
    case DiagnosisCheck::Dns: return QStringLiteral("DNS");
    case DiagnosisCheck::BackgroundTraffic: return QStringLiteral("后台下载");
    case DiagnosisCheck::AppConnectivity: return QStringLiteral("应用联网");
    }
    return QStringLiteral("未知检查");
}

QString diagnosisStatusName(DiagnosisStatus status)
{
    switch (status) {
    case DiagnosisStatus::Pass: return QStringLiteral("通过");
    case DiagnosisStatus::Warn: return QStringLiteral("注意");
    case DiagnosisStatus::Fail: return QStringLiteral("失败");
    case DiagnosisStatus::Skip: return QStringLiteral("跳过");
    case DiagnosisStatus::Unknown: break;
    }
    return QStringLiteral("待检");
}

DiagnosisStatus DiagnosisReport::worstStatus() const
{
    DiagnosisStatus worst = DiagnosisStatus::Skip;
    for (const DiagnosisItem &item : items) {
        if (item.status == DiagnosisStatus::Fail) {
            return DiagnosisStatus::Fail;
        }
        if (item.status == DiagnosisStatus::Warn) {
            worst = DiagnosisStatus::Warn;
        } else if (item.status == DiagnosisStatus::Pass && worst != DiagnosisStatus::Warn) {
            worst = DiagnosisStatus::Pass;
        }
    }
    return worst;
}

DiagnosisItem judgeConnectivity(const ConnectivityFacts &facts)
{
    DiagnosisItem item;
    item.check = DiagnosisCheck::Connectivity;
    if (!facts.adapterName.isEmpty()) {
        item.details << QStringLiteral("网卡：%1").arg(facts.adapterName);
    }
    if (!facts.gateway.isEmpty()) {
        item.details << QStringLiteral("默认网关：%1").arg(facts.gateway);
    }
    if (!facts.adapterUp) {
        item.status = DiagnosisStatus::Fail;
        item.summary = QStringLiteral("网卡未连接");
        return item;
    }
    if (facts.gateway.isEmpty()) {
        item.status = DiagnosisStatus::Fail;
        item.summary = QStringLiteral("未获取到默认网关");
        return item;
    }
    if (!facts.gatewayReachable) {
        item.status = DiagnosisStatus::Fail;
        item.summary = QStringLiteral("默认网关不可达：路由器未响应，检查网线 / Wi-Fi / 路由器电源");
        return item;
    }
    item.details << QStringLiteral("网关 RTT：%1 ms").arg(facts.gatewayAvgRttMs);
    if (facts.externalTotal > 0 && facts.externalOk == 0) {
        item.status = DiagnosisStatus::Fail;
        item.summary = QStringLiteral("外网不可达：网关正常，但所有外部目标均连不上");
        return item;
    }
    if (facts.externalOk < facts.externalTotal) {
        item.status = DiagnosisStatus::Warn;
        item.summary = QStringLiteral("外网部分可达（%1/%2）：个别服务连不上，可能是代理或防火墙拦截")
                           .arg(facts.externalOk)
                           .arg(facts.externalTotal);
        return item;
    }
    item.status = DiagnosisStatus::Pass;
    item.summary = QStringLiteral("网关与外网均可达 · RTT %1 ms").arg(facts.gatewayAvgRttMs);
    return item;
}

DiagnosisItem judgeWlanQuality(const WlanFacts &facts)
{
    DiagnosisItem item;
    item.check = DiagnosisCheck::WlanQuality;
    if (!facts.isWireless) {
        item.status = DiagnosisStatus::Skip;
        item.summary = QStringLiteral("当前是有线连接，WLAN 检查不适用");
        return item;
    }
    item.details << QStringLiteral("SSID：%1").arg(facts.ssid.isEmpty() ? QStringLiteral("N/A") : facts.ssid);
    item.details << QStringLiteral("频段：%1").arg(wifiBandName(facts.band));
    item.details << QStringLiteral("信道：%1").arg(facts.channel);
    item.details << QStringLiteral("协议：%1").arg(facts.radioType.isEmpty() ? QStringLiteral("N/A") : facts.radioType);
    item.details << QStringLiteral("信号：%1").arg(percentText(facts.signalQuality));
    item.details << QStringLiteral("丢包率：%1").arg(percentText(facts.lossPercent));
    item.details << QStringLiteral("RTT 抖动：%1 ms").arg(facts.rttSpreadMs);
    if (facts.sameChannelAps >= 0) {
        item.details << QStringLiteral("同信道邻居 AP：%1 个").arg(facts.sameChannelAps);
    }

    QStringList issues;
    if (facts.band == WifiBand::Band2_4GHz) {
        issues << QStringLiteral("当前在 2.4 GHz");
    }
    if (facts.signalQuality > 0 && facts.signalQuality < kWlanWeakSignalPercent) {
        issues << QStringLiteral("信号偏弱（%1）").arg(percentText(facts.signalQuality));
    }
    if (facts.lossPercent > kWlanWarnLossPercent) {
        issues << QStringLiteral("丢包率偏高（%1）").arg(percentText(facts.lossPercent));
    }
    if (facts.rttSpreadMs > kWlanWarnRttSpreadMs) {
        issues << QStringLiteral("延迟抖动大（%1 ms）").arg(facts.rttSpreadMs);
    }
    if (facts.sameChannelAps >= kWlanWarnSameChannelAps) {
        issues << QStringLiteral("同信道 AP 较多（%1 个）").arg(facts.sameChannelAps);
    }

    if (issues.isEmpty()) {
        item.status = DiagnosisStatus::Pass;
        item.summary = QStringLiteral("%1 · %2 · 信道 %3 · 信号 %4 · 丢包 %5")
                           .arg(facts.ssid.isEmpty() ? QStringLiteral("Wi-Fi") : facts.ssid)
                           .arg(wifiBandName(facts.band))
                           .arg(facts.channel)
                           .arg(percentText(facts.signalQuality))
                           .arg(percentText(facts.lossPercent));
        return item;
    }
    item.status = DiagnosisStatus::Warn;
    item.summary = issues.join(QStringLiteral("；"));
    return item;
}

DiagnosisItem judgeProtocol(const ProtocolFacts &facts)
{
    DiagnosisItem item;
    item.check = DiagnosisCheck::Protocol;
    if (!facts.ipv4.isEmpty()) {
        item.details << QStringLiteral("IPv4：%1").arg(facts.ipv4);
    }
    item.details << QStringLiteral("DNS 服务器：%1 个").arg(facts.dnsCount);
    if (facts.proxyEnabled) {
        item.details << QStringLiteral("系统代理：%1").arg(
            facts.proxyServer.isEmpty() ? QStringLiteral("已开启") : facts.proxyServer);
    } else {
        item.details << QStringLiteral("系统代理：未开启");
    }
    if (facts.mtuTested) {
        item.details << QStringLiteral("大包（1472 字节）测试：%1")
                            .arg(facts.mtuBigOk ? QStringLiteral("通过") : QStringLiteral("不通"));
        if (!facts.mtuBigOk) {
            item.details << QStringLiteral("中等包（1400 字节）测试：%1")
                                .arg(facts.mtuMidOk ? QStringLiteral("通过") : QStringLiteral("不通"));
        }
    }

    if (facts.selfAssigned) {
        item.status = DiagnosisStatus::Fail;
        item.summary = QStringLiteral("网卡拿到的是 169.254 自动地址：没有从路由器获得 DHCP");
        return item;
    }
    if (!facts.ipv4.isEmpty() && !facts.hasGateway) {
        item.status = DiagnosisStatus::Fail;
        item.summary = QStringLiteral("有 IP 地址但没有默认网关");
        return item;
    }
    if (facts.dnsCount == 0) {
        item.status = DiagnosisStatus::Fail;
        item.summary = QStringLiteral("没有配置 DNS 服务器，域名无法解析");
        return item;
    }
    if (facts.proxyEnabled && !facts.proxyReachable) {
        item.status = DiagnosisStatus::Fail;
        item.summary = QStringLiteral("系统代理已开启但端口不可达：代理软件可能未运行，网页与下载都会失败");
        return item;
    }
    if (facts.mtuTested && !facts.mtuBigOk) {
        if (facts.mtuMidOk) {
            item.status = DiagnosisStatus::Warn;
            item.summary = QStringLiteral("路径 MTU 小于 1500（1472 字节大包被丢弃）：多见于 PPPoE 拨号、VPN/代理或路由器 MTU 设置偏小，部分网页与联机游戏可能受影响");
        } else {
            item.status = DiagnosisStatus::Warn;
            item.summary = QStringLiteral("大包与中等包都不通：出口链路 MTU 偏小或中间设备丢包，网页可能打不开");
        }
        return item;
    }
    item.status = DiagnosisStatus::Pass;
    item.summary = QStringLiteral("地址、网关、DNS、代理配置均正常");
    return item;
}

DiagnosisItem judgeDns(const DnsFacts &facts)
{
    DiagnosisItem item;
    item.check = DiagnosisCheck::Dns;
    if (facts.total == 0) {
        item.status = DiagnosisStatus::Skip;
        item.summary = QStringLiteral("没有可解析的域名");
        return item;
    }
    item.details << QStringLiteral("解析成功：%1/%2").arg(facts.resolved).arg(facts.total);
    item.details << QStringLiteral("平均耗时：%1 ms").arg(latencyText(facts.avgMs));
    if (facts.hijackSuspected && !facts.hijackDetail.isEmpty()) {
        item.details << facts.hijackDetail;
    }

    if (facts.resolved == 0) {
        item.status = DiagnosisStatus::Fail;
        item.summary = QStringLiteral("全部域名解析失败：DNS 服务器不可用，检查 DNS 配置或代理软件");
        return item;
    }
    if (facts.hijackSuspected) {
        item.status = DiagnosisStatus::Warn;
        item.summary = QStringLiteral("解析结果与公共 DNS 不一致：可能存在劫持或 CDN 就近解析");
        return item;
    }
    if (facts.avgMs > kDnsWarnAvgMs) {
        item.status = DiagnosisStatus::Warn;
        item.summary = QStringLiteral("DNS 解析偏慢（平均 %1 ms）").arg(latencyText(facts.avgMs));
        return item;
    }
    if (facts.resolved < facts.total) {
        item.status = DiagnosisStatus::Warn;
        item.summary = QStringLiteral("部分域名解析失败（%1/%2）").arg(facts.resolved).arg(facts.total);
        return item;
    }
    item.status = DiagnosisStatus::Pass;
    item.summary = QStringLiteral("%1 个域名全部解析成功 · 平均 %2 ms").arg(facts.total).arg(latencyText(facts.avgMs));
    return item;
}

DiagnosisItem judgeBackgroundTraffic(const BackgroundFacts &facts)
{
    DiagnosisItem item;
    item.check = DiagnosisCheck::BackgroundTraffic;

    if (!facts.trafficSampled) {
        item.status = DiagnosisStatus::Skip;
        item.summary = QStringLiteral("无法读取网卡流量计数，本次跳过");
        return item;
    }

    item.details << QStringLiteral("采样窗口内的平均速率：↓ %1 · ↑ %2")
                        .arg(formatRate(facts.totalRxBytesPerSec), formatRate(facts.totalTxBytesPerSec));

    // 只统计「持续」流量：单次抖动不算。Windows 没有免提权的按进程归因，
    // 因此这里报告总流量，并明确告知不进行进程归因。
    const double total = facts.totalRxBytesPerSec + facts.totalTxBytesPerSec;
    if (total < kBackgroundWarnBytesPerSec) {
        item.status = DiagnosisStatus::Pass;
        item.summary = QStringLiteral("没有持续的后台流量（合计 %1）").arg(formatRate(total));
        return item;
    }

    item.status = DiagnosisStatus::Warn;
    item.summary = QStringLiteral("检测到持续后台流量：%1").arg(formatRate(total));
    item.details << QStringLiteral("若有程序在后台下载/同步/更新，会挤占游戏的带宽与延迟");
    item.details << QStringLiteral("按进程归因需要额外的系统权限，Pulse 暂不读取");
    return item;
}

DiagnosisItem judgeAppConnectivity(const AppConnectivityFacts &facts)
{
    DiagnosisItem item;
    item.check = DiagnosisCheck::AppConnectivity;
    item.details << QStringLiteral("已建立连接：%1 条").arg(facts.establishedConnections);
    for (const QString &service : facts.stoppedCoreServices) {
        item.details << QStringLiteral("服务未运行：%1").arg(service);
    }
    for (const QString &entry : facts.suspiciousHosts) {
        item.details << QStringLiteral("hosts 可疑条目：%1").arg(entry);
    }

    if (!facts.stoppedCoreServices.isEmpty()) {
        item.status = DiagnosisStatus::Fail;
        item.summary = QStringLiteral("核心网络服务未运行：%1").arg(facts.stoppedCoreServices.join(QStringLiteral("、")));
        return item;
    }
    if (!facts.suspiciousHosts.isEmpty()) {
        item.status = DiagnosisStatus::Warn;
        item.summary = QStringLiteral("hosts 文件存在可疑映射，可能与网络异常有关");
        return item;
    }
    item.status = DiagnosisStatus::Pass;
    item.summary = QStringLiteral("系统网络服务正常 · 已建立 %1 条连接").arg(facts.establishedConnections);
    return item;
}

}  // namespace pulse::core
