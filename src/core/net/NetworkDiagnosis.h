#pragma once

#include <QMetaType>
#include <QString>
#include <QStringList>
#include <QVector>

#include <vector>

#include "core/model/SystemSnapshot.h"

namespace pulse::core {

/// 单项诊断的结论等级。Unknown 只出现在尚未执行时。
enum class DiagnosisStatus { Unknown, Pass, Warn, Fail, Skip };

/// 六项固定检查，顺序即展示顺序。
enum class DiagnosisCheck {
    Connectivity,       ///< 网络连接：网卡 / 网关 / 外网
    WlanQuality,        ///< WLAN 质量：频段 / 信号 / 丢包 / 同频干扰
    Protocol,           ///< 网络协议：地址分配 / DNS 配置 / MTU / 代理链路
    Dns,                ///< DNS：解析成功率 / 时延 / 劫持
    BackgroundTraffic,  ///< 后台下载：按进程的实时吞吐
    AppConnectivity,    ///< 应用联网：系统服务 / hosts / 连接数
};

struct DiagnosisItem {
    DiagnosisCheck check = DiagnosisCheck::Connectivity;
    DiagnosisStatus status = DiagnosisStatus::Unknown;
    QString summary;        ///< 一句话结论（给用户看）
    QStringList details;    ///< 明细行（展开时显示）

    bool isFinished() const { return status != DiagnosisStatus::Unknown; }
};

struct DiagnosisReport {
    QVector<DiagnosisItem> items;   ///< 固定六项，顺序同 DiagnosisCheck
    qint64 finishedAtMs = 0;        ///< UTC ms

    DiagnosisStatus worstStatus() const;
};

QString diagnosisCheckTitle(DiagnosisCheck check);
QString diagnosisStatusName(DiagnosisStatus status);

// ---- 判定输入（由 platform 层探测填充，判定逻辑保持纯函数便于单测）----

struct ConnectivityFacts {
    bool adapterUp = false;
    QString adapterName;
    QString gateway;
    bool gatewayReachable = false;
    int gatewayAvgRttMs = 0;
    int externalOk = 0;
    int externalTotal = 0;
};

struct WlanFacts {
    bool isWireless = false;
    QString ssid;
    WifiBand band = WifiBand::Unknown;
    quint32 channel = 0;
    QString radioType;
    quint32 signalQuality = 0;
    double lossPercent = 0.0;
    int rttSpreadMs = 0;
    int sameChannelAps = -1;    ///< <0 表示未扫描
};

struct ProtocolFacts {
    QString ipv4;
    bool selfAssigned = false;
    bool hasGateway = false;
    int dnsCount = 0;
    bool proxyEnabled = false;
    QString proxyServer;
    bool proxyReachable = false;
    bool mtuTested = false;
    bool mtuBigOk = true;    ///< 1472 字节载荷（DF）是否可通，对应 1500 的链路 MTU
    bool mtuMidOk = true;    ///< 1472 不通时补测 1400 字节载荷是否可通
};

struct DnsFacts {
    int total = 0;
    int resolved = 0;
    int avgMs = 0;
    bool hijackSuspected = false;
    QString hijackDetail;
};

struct BackgroundFacts {
    /// 两次网卡计数采样是否成功；失败时该项判为「跳过」而不是「正常」。
    bool trafficSampled = false;
    double totalRxBytesPerSec = 0.0;
    double totalTxBytesPerSec = 0.0;
};

struct AppConnectivityFacts {
    QStringList stoppedCoreServices;
    QStringList suspiciousHosts;
    int establishedConnections = 0;
};

DiagnosisItem judgeConnectivity(const ConnectivityFacts &facts);
DiagnosisItem judgeWlanQuality(const WlanFacts &facts);
DiagnosisItem judgeProtocol(const ProtocolFacts &facts);
DiagnosisItem judgeDns(const DnsFacts &facts);
DiagnosisItem judgeBackgroundTraffic(const BackgroundFacts &facts);
DiagnosisItem judgeAppConnectivity(const AppConnectivityFacts &facts);

}  // namespace pulse::core

Q_DECLARE_METATYPE(pulse::core::DiagnosisItem)
Q_DECLARE_METATYPE(pulse::core::DiagnosisReport)
