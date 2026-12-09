#pragma once

#include "ui/pages/Page.h"

class QLabel;
class QPushButton;

namespace pulse::core {
class DiagnosisController;
class SpeedTestController;
class WifiSwitchController;
struct NetworkInfo;
} // namespace pulse::core

namespace pulse::ui {

class KeyValueTable;
class LineChart;
class MetricTile;
class HardwareHero;
class SectionPanel;
class SpeedTestDialog;
class NetworkDiagnosisDialog;

class NetworkPage : public Page
{
    Q_OBJECT

public:
    explicit NetworkPage(QWidget *parent = nullptr);
    void setSnapshot(const core::SystemSnapshot &snapshot) override;

    /// 吞吐量曲线：最近 60 个采样点（约 60 s），单位 KB/s。
    void applyHistory(const core::HistorySnapshot &history) override;
    void setChartRangeSeconds(int seconds) override;

    /// 由装配点注入（main.cpp）；为空时入口按钮禁用。
    void setSpeedTestController(core::SpeedTestController *controller);

    /// 由装配点注入（main.cpp）；为空时「切到 5 GHz」按钮禁用。
    void setWifiSwitchController(core::WifiSwitchController *controller);

    /// 由装配点注入（main.cpp）；为空时「网络诊断」按钮禁用。
    void setDiagnosisController(core::DiagnosisController *controller);

private:
    void openSpeedTest();
    void openDiagnosis();
    void startWifiSwitch();
    void renderWifi(const core::NetworkInfo *wifi);
    void renderConnectivity(const core::ConnectivityInfo &info);
    void setWifiHint(const QString &text, const char *level);
    void setConnHint(const QString &text, const char *level);
    void repolishHint();

    MetricTile *m_a = nullptr;
    MetricTile *m_b = nullptr;
    MetricTile *m_c = nullptr;
    MetricTile *m_d = nullptr;
    LineChart *m_chart = nullptr;
    class RangeSelector *m_range = nullptr;
    core::HistorySnapshot m_history;
    int m_rangeSeconds = 60;
    void renderChart();
    KeyValueTable *m_table = nullptr;
    HardwareHero *m_hero = nullptr;

    QPushButton *m_speedTestButton = nullptr;
    SpeedTestDialog *m_speedTestDialog = nullptr;
    core::SpeedTestController *m_speedTest = nullptr;

    QPushButton *m_diagnosisButton = nullptr;
    NetworkDiagnosisDialog *m_diagnosisDialog = nullptr;
    core::DiagnosisController *m_diagnosis = nullptr;

    SectionPanel *m_wifiPanel = nullptr;
    KeyValueTable *m_wifiTable = nullptr;
    QLabel *m_wifiHint = nullptr;
    QPushButton *m_wifiSwitchButton = nullptr;
    core::WifiSwitchController *m_wifiSwitch = nullptr;
    core::WifiBand m_lastBand = core::WifiBand::Unknown;
    QString m_wifiFeedback;   ///< 切频结果文案，频段变化后清空
    bool m_wifiFeedbackOk = false;
    bool m_wifiIs24GHz = false;
    bool m_switching = false;

    SectionPanel *m_connPanel = nullptr;
    KeyValueTable *m_connTable = nullptr;
    QLabel *m_connHint = nullptr;
};

} // namespace pulse::ui
