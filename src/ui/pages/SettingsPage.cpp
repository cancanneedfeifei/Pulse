#include "ui/pages/SettingsPage.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "ui/widgets/PageHeader.h"
#include "ui/widgets/SectionPanel.h"

namespace pulse::ui {
namespace {

constexpr int kIntervals[] = {500, 1000, 2000, 5000};

struct ChartRange {
    int seconds;
    QString label;
};

const ChartRange kChartRanges[] = {
    {60, QStringLiteral("1 分钟")},
    {180, QStringLiteral("3 分钟")},
    {300, QStringLiteral("5 分钟")},
};

QLabel *makeHint(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("settingsHint"));
    return label;
}

} // namespace

SettingsPage::SettingsPage(QWidget *parent)
    : Page(parent)
{
    setObjectName(QStringLiteral("settingsPage"));

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(16);
    outer->addWidget(new PageHeader(QStringLiteral("设置"), this));

    auto *body = new QHBoxLayout();
    body->setSpacing(20);

    m_nav = new QListWidget(this);
    m_nav->setObjectName(QStringLiteral("settingsNav"));
    m_nav->setFixedWidth(150);
    m_nav->setFocusPolicy(Qt::NoFocus);
    m_nav->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_nav->addItem(QStringLiteral("主界面"));
    m_nav->addItem(QStringLiteral("任务栏"));
    m_nav->addItem(QStringLiteral("监控项"));
    m_nav->addItem(QStringLiteral("告警阈值"));
    m_nav->addItem(QStringLiteral("关于"));
    body->addWidget(m_nav, 0, Qt::AlignTop);

    m_content = new QStackedWidget(this);
    m_content->setObjectName(QStringLiteral("settingsContent"));
    body->addWidget(m_content, 1);

    outer->addLayout(body, 1);

    buildPages();
    connect(m_nav, &QListWidget::currentRowChanged, m_content, &QStackedWidget::setCurrentIndex);
    m_nav->setCurrentRow(0);

    auto *footer = new QHBoxLayout();
    footer->addStretch(1);
    auto *reset = new QPushButton(QStringLiteral("重置默认"), this);
    reset->setObjectName(QStringLiteral("resetSettingsButton"));
    reset->setCursor(Qt::PointingHandCursor);
    footer->addWidget(reset);
    outer->addLayout(footer);

    connect(reset, &QPushButton::clicked, this, [this]() {
        applySettings(core::AppSettings{});
        emitChanged();
    });
}

void SettingsPage::buildPages()
{
    // ---------------- 主界面 ----------------
    auto *mainPage = new QWidget(this);
    auto *mainLayout = new QVBoxLayout(mainPage);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(16);

    auto *windowPanel = new SectionPanel(QStringLiteral("窗口行为"), mainPage);
    auto *windowBody = new QWidget(windowPanel);
    auto *windowLayout = new QVBoxLayout(windowBody);
    windowLayout->setContentsMargins(0, 0, 0, 0);
    windowLayout->setSpacing(8);

    m_closeToTray = new QCheckBox(QStringLiteral("关闭窗口时最小化到托盘（否则退出程序）"), windowBody);
    m_closeToTray->setObjectName(QStringLiteral("closeToTrayCheck"));
    windowLayout->addWidget(m_closeToTray);
    windowLayout->addWidget(makeHint(QStringLiteral("托盘模式下关闭按钮只隐藏窗口；关闭本项后关闭窗口会直接退出。"), windowBody));
    windowPanel->setContent(windowBody);
    mainLayout->addWidget(windowPanel);

    auto *startupPanel = new SectionPanel(QStringLiteral("启动"), mainPage);
    auto *startupBody = new QWidget(startupPanel);
    auto *startupLayout = new QVBoxLayout(startupBody);
    startupLayout->setContentsMargins(0, 0, 0, 0);
    startupLayout->setSpacing(8);

    m_autoStart = new QCheckBox(QStringLiteral("开机时自动启动 Pulse"), startupBody);
    m_autoStart->setObjectName(QStringLiteral("autoStartCheck"));
    startupLayout->addWidget(m_autoStart);
    startupLayout->addWidget(makeHint(
        QStringLiteral("登录 Windows 后自动在托盘启动，不弹出主窗口。"
                       "写入当前用户启动项，无需管理员权限。"),
        startupBody));
    startupPanel->setContent(startupBody);
    mainLayout->addWidget(startupPanel);
    mainLayout->addStretch(1);
    m_content->addWidget(mainPage);

    // ---------------- 任务栏 ----------------
    auto *taskbarPage = new QWidget(this);
    auto *taskbarLayout = new QVBoxLayout(taskbarPage);
    taskbarLayout->setContentsMargins(0, 0, 0, 0);
    taskbarLayout->setSpacing(16);

    auto *monitorPanel = new SectionPanel(QStringLiteral("任务栏监控"), taskbarPage);
    auto *monitorBody = new QWidget(monitorPanel);
    auto *monitorLayout = new QVBoxLayout(monitorBody);
    monitorLayout->setContentsMargins(0, 0, 0, 0);
    monitorLayout->setSpacing(8);

    m_taskbarEnabled = new QCheckBox(QStringLiteral("显示任务栏监控条"), monitorBody);
    m_taskbarEnabled->setObjectName(QStringLiteral("taskbarMonitorCheck"));
    monitorLayout->addWidget(m_taskbarEnabled);
    monitorPanel->setContent(monitorBody);
    taskbarLayout->addWidget(monitorPanel);

    auto *itemsPanel = new SectionPanel(QStringLiteral("显示项"), taskbarPage);
    auto *itemsBody = new QWidget(itemsPanel);
    auto *itemsLayout = new QVBoxLayout(itemsBody);
    itemsLayout->setContentsMargins(0, 0, 0, 0);
    itemsLayout->setSpacing(6);

    m_showCpu = new QCheckBox(QStringLiteral("CPU 使用率与温度"), itemsBody);
    m_showGpu = new QCheckBox(QStringLiteral("GPU 使用率与温度"), itemsBody);
    m_showMemory = new QCheckBox(QStringLiteral("内存已用 / 总量"), itemsBody);
    m_showVram = new QCheckBox(QStringLiteral("独立显卡显存"), itemsBody);
    m_showCpu->setObjectName(QStringLiteral("taskbarShowCpu"));
    m_showGpu->setObjectName(QStringLiteral("taskbarShowGpu"));
    m_showMemory->setObjectName(QStringLiteral("taskbarShowMemory"));
    m_showVram->setObjectName(QStringLiteral("taskbarShowVram"));
    for (QCheckBox *box : {m_showCpu, m_showGpu, m_showMemory, m_showVram}) {
        itemsLayout->addWidget(box);
    }
    itemsPanel->setContent(itemsBody);
    taskbarLayout->addWidget(itemsPanel);
    taskbarLayout->addStretch(1);
    m_content->addWidget(taskbarPage);

    // ---------------- 监控项 ----------------
    auto *monitorPage = new QWidget(this);
    auto *monitorPageLayout = new QVBoxLayout(monitorPage);
    monitorPageLayout->setContentsMargins(0, 0, 0, 0);
    monitorPageLayout->setSpacing(16);

    auto *samplingPanel = new SectionPanel(QStringLiteral("采样"), monitorPage);
    auto *samplingBody = new QWidget(samplingPanel);
    auto *samplingLayout = new QFormLayout(samplingBody);
    samplingLayout->setContentsMargins(0, 0, 0, 0);
    samplingLayout->setSpacing(8);
    samplingLayout->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);

    m_interval = new QComboBox(samplingBody);
    m_interval->setObjectName(QStringLiteral("samplingInterval"));
    for (int ms : kIntervals) {
        m_interval->addItem(QStringLiteral("%1 ms").arg(ms), ms);
    }
    samplingLayout->addRow(QStringLiteral("采样间隔"), m_interval);
    samplingLayout->addRow(QString(), makeHint(QStringLiteral("间隔越短越实时，CPU 占用也越高。"), samplingBody));
    samplingPanel->setContent(samplingBody);
    monitorPageLayout->addWidget(samplingPanel);

    auto *chartPanel = new SectionPanel(QStringLiteral("图表"), monitorPage);
    auto *chartBody = new QWidget(chartPanel);
    auto *chartLayout = new QFormLayout(chartBody);
    chartLayout->setContentsMargins(0, 0, 0, 0);
    chartLayout->setSpacing(8);
    chartLayout->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);
    m_chartRange = new QComboBox(chartBody);
    m_chartRange->setObjectName(QStringLiteral("chartRange"));
    for (const auto &range : kChartRanges) {
        m_chartRange->addItem(range.label, range.seconds);
    }
    chartLayout->addRow(QStringLiteral("默认时间范围"), m_chartRange);
    chartPanel->setContent(chartBody);
    monitorPageLayout->addWidget(chartPanel);
    monitorPageLayout->addStretch(1);
    m_content->addWidget(monitorPage);

    // ---------------- 告警阈值 ----------------
    auto *alertPage = new QWidget(this);
    auto *alertLayout = new QVBoxLayout(alertPage);
    alertLayout->setContentsMargins(0, 0, 0, 0);
    alertLayout->setSpacing(16);

    auto *temperaturePanel = new SectionPanel(QStringLiteral("高温报警"), alertPage);
    auto *temperatureBody = new QWidget(temperaturePanel);
    auto *temperatureLayout = new QVBoxLayout(temperatureBody);
    temperatureLayout->setContentsMargins(0, 0, 0, 0);
    temperatureLayout->setSpacing(8);

    m_alertEnabled = new QCheckBox(QStringLiteral("启用高温报警弹窗"), temperatureBody);
    m_alertEnabled->setObjectName(QStringLiteral("temperatureAlertCheck"));
    temperatureLayout->addWidget(m_alertEnabled);

    auto *thresholdForm = new QFormLayout();
    thresholdForm->setContentsMargins(0, 0, 0, 0);
    thresholdForm->setSpacing(8);
    thresholdForm->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);

    m_alertThreshold = new QDoubleSpinBox(temperatureBody);
    m_alertThreshold->setObjectName(QStringLiteral("alertThreshold"));
    m_alertThreshold->setRange(40.0, 110.0);
    m_alertThreshold->setDecimals(0);
    m_alertThreshold->setSuffix(QStringLiteral(" °C"));
    thresholdForm->addRow(QStringLiteral("温度阈值"), m_alertThreshold);

    m_alertCooldown = new QSpinBox(temperatureBody);
    m_alertCooldown->setObjectName(QStringLiteral("alertCooldown"));
    m_alertCooldown->setRange(10, 600);
    m_alertCooldown->setSuffix(QStringLiteral(" 秒"));
    thresholdForm->addRow(QStringLiteral("提醒间隔"), m_alertCooldown);
    temperatureLayout->addLayout(thresholdForm);
    temperatureLayout->addWidget(makeHint(
        QStringLiteral("CPU 或任一 GPU 温度超过阈值时，通过托盘气泡提醒一次；提醒间隔内不重复弹窗。"),
        temperatureBody));
    temperaturePanel->setContent(temperatureBody);
    alertLayout->addWidget(temperaturePanel);

    auto *systemPanel = new SectionPanel(QStringLiteral("系统提醒"), alertPage);
    auto *systemBody = new QWidget(systemPanel);
    auto *systemLayout = new QVBoxLayout(systemBody);
    systemLayout->setContentsMargins(0, 0, 0, 0);
    systemLayout->setSpacing(8);

    m_networkAlert = new QCheckBox(QStringLiteral("网络不可用或系统代理不通时提醒"), systemBody);
    m_networkAlert->setObjectName(QStringLiteral("networkAlertCheck"));
    systemLayout->addWidget(m_networkAlert);

    m_wifiBandAlert = new QCheckBox(QStringLiteral("Wi-Fi 频段为 2.4 GHz 时提醒"), systemBody);
    m_wifiBandAlert->setObjectName(QStringLiteral("wifiBandAlertCheck"));
    systemLayout->addWidget(m_wifiBandAlert);

    m_diskAlert = new QCheckBox(QStringLiteral("磁盘剩余空间不足时提醒"), systemBody);
    m_diskAlert->setObjectName(QStringLiteral("diskAlertCheck"));
    systemLayout->addWidget(m_diskAlert);

    auto *diskForm = new QFormLayout();
    diskForm->setContentsMargins(0, 0, 0, 0);
    diskForm->setSpacing(8);
    diskForm->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);

    m_diskThreshold = new QDoubleSpinBox(systemBody);
    m_diskThreshold->setObjectName(QStringLiteral("diskAlertThreshold"));
    m_diskThreshold->setRange(1.0, 50.0);
    m_diskThreshold->setDecimals(0);
    m_diskThreshold->setSuffix(QStringLiteral(" %"));
    diskForm->addRow(QStringLiteral("剩余低于"), m_diskThreshold);
    systemLayout->addLayout(diskForm);

    m_cpuAlert = new QCheckBox(QStringLiteral("CPU 持续 90% 以上时提醒"), systemBody);
    m_cpuAlert->setObjectName(QStringLiteral("cpuAlertCheck"));
    systemLayout->addWidget(m_cpuAlert);

    systemLayout->addWidget(makeHint(
        QStringLiteral("这些提醒只在托盘气泡里出现，不弹窗、不打断全屏程序；同类提醒有冷却时间，不会重复刷屏。"),
        systemBody));
    systemPanel->setContent(systemBody);
    alertLayout->addWidget(systemPanel);

    alertLayout->addStretch(1);
    m_content->addWidget(alertPage);

    // ---------------- 关于 ----------------
    auto *aboutPage = new QWidget(this);
    auto *aboutLayout = new QVBoxLayout(aboutPage);
    aboutLayout->setContentsMargins(0, 0, 0, 0);
    aboutLayout->setSpacing(16);

    auto *aboutPanel = new SectionPanel(QStringLiteral("Pulse"), aboutPage);
    auto *aboutBody = new QWidget(aboutPanel);
    auto *aboutBodyLayout = new QVBoxLayout(aboutBody);
    aboutBodyLayout->setContentsMargins(0, 0, 0, 0);
    aboutBodyLayout->setSpacing(6);

    m_aboutVersion = new QLabel(QStringLiteral("版本 0.1.0"), aboutBody);
    m_aboutVersion->setObjectName(QStringLiteral("settingsNote"));
    m_aboutStorage = new QLabel(QStringLiteral("设置存储：%1").arg(core::AppSettingsStore::storageLocation()),
                                aboutBody);
    m_aboutStorage->setObjectName(QStringLiteral("settingsHint"));
    m_aboutStorage->setWordWrap(true);
    aboutBodyLayout->addWidget(m_aboutVersion);
    aboutBodyLayout->addWidget(m_aboutStorage);
    aboutPanel->setContent(aboutBody);
    aboutLayout->addWidget(aboutPanel);
    aboutLayout->addStretch(1);
    m_content->addWidget(aboutPage);

    // ---------------- 变更联动 ----------------
    const auto connectCheck = [this](QCheckBox *box) {
        connect(box, &QCheckBox::toggled, this, [this]() {
            syncFromWidgets();
            emitChanged();
        });
    };
    for (QCheckBox *box : {m_closeToTray, m_taskbarEnabled, m_showCpu, m_showGpu, m_showMemory,
                           m_showVram, m_alertEnabled, m_networkAlert, m_wifiBandAlert, m_diskAlert,
                           m_cpuAlert}) {
        connectCheck(box);
    }
    // 开机自启不在 AppSettings 里：真实状态由平台注册表持有，这里只转发用户意图
    connect(m_autoStart, &QCheckBox::toggled, this, [this](bool enabled) {
        emit autoStartRequested(enabled);
    });
    connect(m_interval, &QComboBox::currentIndexChanged, this, [this]() {
        syncFromWidgets();
        emitChanged();
    });
    connect(m_chartRange, &QComboBox::currentIndexChanged, this, [this]() {
        syncFromWidgets();
        emitChanged();
    });
    connect(m_alertThreshold, &QDoubleSpinBox::valueChanged, this, [this]() {
        syncFromWidgets();
        emitChanged();
    });
    connect(m_alertCooldown, &QSpinBox::valueChanged, this, [this]() {
        syncFromWidgets();
        emitChanged();
    });
    connect(m_diskThreshold, &QDoubleSpinBox::valueChanged, this, [this]() {
        syncFromWidgets();
        emitChanged();
    });
}

void SettingsPage::applySettings(const core::AppSettings &settings)
{
    m_settings = settings;

    const QSignalBlocker blockClose(m_closeToTray);
    const QSignalBlocker blockTaskbar(m_taskbarEnabled);
    const QSignalBlocker blockCpu(m_showCpu);
    const QSignalBlocker blockGpu(m_showGpu);
    const QSignalBlocker blockMemory(m_showMemory);
    const QSignalBlocker blockVram(m_showVram);
    const QSignalBlocker blockInterval(m_interval);
    const QSignalBlocker blockRange(m_chartRange);
    const QSignalBlocker blockAlert(m_alertEnabled);
    const QSignalBlocker blockThreshold(m_alertThreshold);
    const QSignalBlocker blockCooldown(m_alertCooldown);
    const QSignalBlocker blockNetwork(m_networkAlert);
    const QSignalBlocker blockWifiBand(m_wifiBandAlert);
    const QSignalBlocker blockDisk(m_diskAlert);
    const QSignalBlocker blockDiskPercent(m_diskThreshold);
    const QSignalBlocker blockCpuAlert(m_cpuAlert);

    m_closeToTray->setChecked(m_settings.closeToTray);
    m_taskbarEnabled->setChecked(m_settings.taskbarMonitor);
    m_showCpu->setChecked(m_settings.showCpu);
    m_showGpu->setChecked(m_settings.showGpu);
    m_showMemory->setChecked(m_settings.showMemory);
    m_showVram->setChecked(m_settings.showVram);

    const int intervalIndex = m_interval->findData(m_settings.samplingIntervalMs);
    m_interval->setCurrentIndex(intervalIndex >= 0 ? intervalIndex : 1);
    const int rangeIndex = m_chartRange->findData(m_settings.chartRangeSeconds);
    m_chartRange->setCurrentIndex(rangeIndex >= 0 ? rangeIndex : 0);

    m_alertEnabled->setChecked(m_settings.temperatureAlertEnabled);
    m_alertThreshold->setValue(m_settings.temperatureThresholdC);
    m_alertCooldown->setValue(m_settings.alertCooldownSeconds);
    m_networkAlert->setChecked(m_settings.networkAlertEnabled);
    m_wifiBandAlert->setChecked(m_settings.wifiBandAlertEnabled);
    m_diskAlert->setChecked(m_settings.diskAlertEnabled);
    m_diskThreshold->setValue(m_settings.diskAlertThresholdPercent);
    m_cpuAlert->setChecked(m_settings.cpuAlertEnabled);
}

void SettingsPage::setAutoStartEnabled(bool enabled)
{
    if (m_autoStart == nullptr) {
        return;
    }
    const QSignalBlocker blocker(m_autoStart);
    m_autoStart->setChecked(enabled);
}

void SettingsPage::syncFromWidgets()
{
    m_settings.closeToTray = m_closeToTray->isChecked();
    m_settings.taskbarMonitor = m_taskbarEnabled->isChecked();
    m_settings.showCpu = m_showCpu->isChecked();
    m_settings.showGpu = m_showGpu->isChecked();
    m_settings.showMemory = m_showMemory->isChecked();
    m_settings.showVram = m_showVram->isChecked();
    m_settings.samplingIntervalMs = m_interval->currentData().toInt();
    m_settings.chartRangeSeconds = m_chartRange->currentData().toInt();
    m_settings.temperatureAlertEnabled = m_alertEnabled->isChecked();
    m_settings.temperatureThresholdC = m_alertThreshold->value();
    m_settings.alertCooldownSeconds = m_alertCooldown->value();
    m_settings.networkAlertEnabled = m_networkAlert->isChecked();
    m_settings.wifiBandAlertEnabled = m_wifiBandAlert->isChecked();
    m_settings.diskAlertEnabled = m_diskAlert->isChecked();
    m_settings.diskAlertThresholdPercent = m_diskThreshold->value();
    m_settings.cpuAlertEnabled = m_cpuAlert->isChecked();
}

void SettingsPage::emitChanged()
{
    emit settingsChanged(m_settings);
}

void SettingsPage::setSnapshot(const core::SystemSnapshot &snapshot)
{
    Q_UNUSED(snapshot);
}

} // namespace pulse::ui
