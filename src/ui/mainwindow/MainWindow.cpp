#include "ui/mainwindow/MainWindow.h"

#include <QHBoxLayout>
#include <QCloseEvent>
#include <QGuiApplication>
#include <QLabel>
#include <QScreen>
#include <QScrollArea>
#include <QShortcut>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QWidget>

#include "core/analysis/UsageStatistics.h"
#include "core/model/HistorySnapshot.h"
#include "ui/mainwindow/SideNav.h"
#include "ui/mainwindow/TopBar.h"
#include "ui/pages/CpuPage.h"
#include "ui/pages/GpuPage.h"
#include "ui/pages/MemoryPage.h"
#include "ui/pages/NetworkPage.h"
#include "ui/pages/OverviewPage.h"
#include "ui/pages/Page.h"
#include "ui/pages/PowerPage.h"
#include "ui/pages/SettingsPage.h"
#include "ui/pages/StoragePage.h"
#include "ui/theme/Theme.h"
#include "ui/widgets/TaskbarMonitor.h"
#include "ui/pages/SettingsPage.h"

namespace pulse::ui {
namespace {

/// Overview 卡片的"参照线"窗口：5 分钟均值
constexpr qint64 kReferenceWindowMs = 5 * 60 * 1000;

QWidget *makePage(NavId id, QWidget *parent)
{
    switch (id) {
    case NavId::Overview: return new OverviewPage(parent);
    case NavId::Cpu:      return new CpuPage(parent);
    case NavId::Gpu:      return new GpuPage(parent);
    case NavId::Memory:   return new MemoryPage(parent);
    case NavId::Storage:  return new StoragePage(parent);
    case NavId::Network:  return new NetworkPage(parent);
    case NavId::Power:    return new PowerPage(parent);
    case NavId::Settings: return new SettingsPage(parent);
    case NavId::Count:    break;
    }
    return nullptr;
}

/// 页面套一层滚动区：窗口缩到最小时内容可滚动，不裁切。
QScrollArea *wrapScrollable(QWidget *page, QWidget *parent)
{
    auto *area = new QScrollArea(parent);
    area->setObjectName(QStringLiteral("pageScroll"));
    area->setWidget(page);
    area->setWidgetResizable(true);
    area->setFrameShape(QFrame::NoFrame);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->viewport()->setAutoFillBackground(false);
    return area;
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("Pulse"));
    setMinimumSize(1024, 640);

    // 默认开窗给足空间（1600x900）；屏幕装不下时按可用区域的九折收敛，再居中
    if (const QScreen *screen = QGuiApplication::primaryScreen()) {
        const QSize available = screen->availableGeometry().size();
        const QSize preferred = QSize(1600, 900)
                                    .boundedTo(QSize(available.width() * 9 / 10,
                                                     available.height() * 9 / 10));
        resize(preferred);
        move(screen->availableGeometry().center() - QPoint(preferred.width() / 2 + 1,
                                                           preferred.height() / 2 + 1));
    } else {
        resize(1600, 900);
    }
    buildUi();

    // 记住上次的窗口大小/位置；几何数据由 core 存储，UI 不直接碰文件
    const QByteArray geometry = core::AppSettingsStore::loadWindowGeometry();
    if (!geometry.isEmpty()) {
        restoreGeometry(geometry);
    }

    // 任务栏监控条：独立顶层窗口（任务栏未就绪时自动隐藏，定时重试定位）
    m_taskbarMonitor = new TaskbarMonitor();
    m_taskbarMonitor->show();
}

void MainWindow::buildUi()
{
    const auto &m = theme::metrics();

    auto *central = new QWidget(this);
    central->setObjectName(QStringLiteral("centralWidget"));

    auto *outer = new QVBoxLayout(central);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    m_topBar = new TopBar(central);
    outer->addWidget(m_topBar);

    auto *body = new QHBoxLayout();
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(0);

    m_sideNav = new SideNav(central);
    body->addWidget(m_sideNav);

    auto *content = new QWidget(central);
    content->setObjectName(QStringLiteral("contentArea"));
    auto *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(m.pagePadding, m.pagePadding,
                                      m.pagePadding, m.pagePadding);
    contentLayout->setSpacing(0);

    m_stack = new QStackedWidget(content);
    m_stack->setObjectName(QStringLiteral("pageStack"));
    for (int i = 0; i < kNavCount; ++i) {
        const auto id = static_cast<NavId>(i);
        QWidget *page = makePage(id, nullptr);
        if (auto *asPage = dynamic_cast<Page *>(page)) {
            m_pages.push_back(asPage);
        }
        switch (id) {
        case NavId::Overview: m_overview = static_cast<OverviewPage *>(page); break;
        case NavId::Cpu:      m_cpuPage = static_cast<CpuPage *>(page); break;
        case NavId::Memory:   m_memoryPage = static_cast<MemoryPage *>(page); break;
        case NavId::Network:  m_networkPage = static_cast<NetworkPage *>(page); break;
        case NavId::Settings: m_settingsPage = static_cast<SettingsPage *>(page); break;
        default: break;
        }
        m_stack->addWidget(wrapScrollable(page, m_stack));
    }
    contentLayout->addWidget(m_stack);

    body->addWidget(content, 1);
    outer->addLayout(body, 1);

    setCentralWidget(central);

    connect(m_sideNav, &SideNav::navRequested, this, &MainWindow::showPage);

    for (int i = 0; i < kNavCount; ++i) {
        auto *shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+%1").arg(i + 1)), this);
        connect(shortcut, &QShortcut::activated, this,
                [this, i]() { showPage(static_cast<NavId>(i)); });
    }
}

void MainWindow::showPage(NavId id)
{
    const int index = static_cast<int>(id);
    if (index < 0 || index >= m_stack->count()) {
        return;
    }
    m_stack->setCurrentIndex(index);
    m_sideNav->setCurrent(id);
    refreshCurrentPage();   // 页面在后台期间不刷新，切回来时补一次
}

NavId MainWindow::currentPage() const
{
    return static_cast<NavId>(m_stack->currentIndex());
}

ui::Page *MainWindow::visiblePage() const
{
    auto *area = qobject_cast<QScrollArea *>(m_stack->currentWidget());
    return area != nullptr ? qobject_cast<Page *>(area->widget()) : nullptr;
}

void MainWindow::refreshCurrentPage()
{
    ui::Page *page = visiblePage();
    if (page == nullptr) {
        return;
    }
    if (m_hasSnapshot) {
        page->setSnapshot(m_lastSnapshot);
    }
    if (m_hasHistory) {
        page->applyHistory(m_lastHistory);
        if (page == m_overview) {
            m_overview->setHistory(m_lastHistory.cpuUsage.values);
        }
    }
}

void MainWindow::setSnapshot(const core::SystemSnapshot &snapshot)
{
    // 只刷新当前可见页：隐藏页面继续刷新等于白烧 CPU（1 Hz × 8 页）。
    // 切页时由 refreshCurrentPage() 用缓存补一次。
    m_lastSnapshot = snapshot;
    m_hasSnapshot = true;

    if (auto *page = visiblePage()) {
        page->setSnapshot(snapshot);
    }
    if (m_taskbarMonitor != nullptr) {
        m_taskbarMonitor->setSnapshot(snapshot);
    }
}

void MainWindow::applyAppSettings(const core::AppSettings &settings)
{
    m_closeToTray = settings.closeToTray;

    if (m_taskbarMonitor != nullptr) {
        TaskbarMonitor::DisplayOptions options;
        options.cpu = settings.showCpu;
        options.gpu = settings.showGpu;
        options.memory = settings.showMemory;
        options.vram = settings.showVram;
        m_taskbarMonitor->setDisplayOptions(options);
        m_taskbarMonitor->setActive(settings.taskbarMonitor);
    }

    for (Page *page : m_pages) {
        if (page != nullptr) {
            page->setChartRangeSeconds(settings.chartRangeSeconds);
        }
    }
}

void MainWindow::setTaskbarMonitorVisible(bool visible)
{
    if (m_taskbarMonitor == nullptr) {
        return;
    }
    m_taskbarMonitor->setActive(visible);
}

void MainWindow::setSpeedTestController(core::SpeedTestController *controller)
{
    if (m_networkPage != nullptr) {
        m_networkPage->setSpeedTestController(controller);
    }
}

void MainWindow::setWifiSwitchController(core::WifiSwitchController *controller)
{
    if (m_networkPage != nullptr) {
        m_networkPage->setWifiSwitchController(controller);
    }
}

void MainWindow::setDiagnosisController(core::DiagnosisController *controller)
{
    if (m_networkPage != nullptr) {
        m_networkPage->setDiagnosisController(controller);
    }
}

void MainWindow::setHistory(const core::HistorySnapshot &history)
{
    // 与 setSnapshot 同理：只更新当前页，切页时补刷。
    m_lastHistory = history;
    m_hasHistory = true;

    // 5 分钟均值对照：与曲线同一份历史，避免再算一遍数据
    const qint64 nowMs = history.cpuUsage.timestampsMs.empty()
                             ? 0
                             : history.cpuUsage.timestampsMs.back();
    std::optional<double> gpuDelta;
    if (nowMs > 0) {
        const core::GpuInfo *gpu = nullptr;
        if (m_hasSnapshot) {
            for (const auto &candidate : m_lastSnapshot.gpus) {
                if (candidate.isPrimary) {
                    gpu = &candidate;
                    break;
                }
            }
            if (gpu == nullptr && !m_lastSnapshot.gpus.empty()) {
                gpu = &m_lastSnapshot.gpus.front();
            }
        }
        if (gpu != nullptr) {
            if (const auto *entry = history.gpu(core::gpuDeviceKey(*gpu))) {
                gpuDelta = core::percentChangeFromMean(entry->usage, nowMs, kReferenceWindowMs);
            }
        }
    }

    m_overview->setUsageReferences(
        nowMs > 0 ? core::percentChangeFromMean(history.cpuUsage, nowMs, kReferenceWindowMs)
                  : std::nullopt,
        gpuDelta,
        nowMs > 0 ? core::percentChangeFromMean(history.memoryUsage, nowMs, kReferenceWindowMs)
                  : std::nullopt);

    if (Page *page = visiblePage()) {
        page->applyHistory(history);
        if (page == m_overview && m_overview != nullptr) {
            m_overview->setHistory(history.cpuUsage.values);
        }
    }
}

void MainWindow::setTrayModeEnabled(bool enabled)
{
    m_trayModeEnabled = enabled;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    // 隐藏到托盘也保存：下次从托盘恢复时保持同样的位置
    core::AppSettingsStore::saveWindowGeometry(saveGeometry());

    if (m_trayModeEnabled && m_closeToTray) {
        hide();
        event->ignore();
        emit hiddenToTray();
        return;
    }
    QMainWindow::closeEvent(event);
    if (m_trayModeEnabled && !m_closeToTray) {
        QCoreApplication::quit();
    }
}

} // namespace pulse::ui
