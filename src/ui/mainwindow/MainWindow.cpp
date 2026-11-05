#include "ui/mainwindow/MainWindow.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QShortcut>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QWidget>

#include "ui/mainwindow/SideNav.h"
#include "ui/mainwindow/TopBar.h"
#include "ui/pages/CpuPage.h"
#include "ui/pages/GpuPage.h"
#include "ui/pages/MemoryPage.h"
#include "ui/pages/NetworkPage.h"
#include "ui/pages/OverviewPage.h"
#include "ui/pages/PowerPage.h"
#include "ui/pages/SettingsPage.h"
#include "ui/pages/StoragePage.h"
#include "ui/pages/Page.h"
#include "ui/theme/Theme.h"

namespace pulse::ui {
namespace {

QWidget *makePlaceholderPage(NavId id, QWidget *parent)
{
    auto *page = new QWidget(parent);
    page->setObjectName(navPageObjectName(id));

    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    auto *title = new QLabel(navLabel(id), page);
    title->setObjectName(QStringLiteral("pageTitle"));
    layout->addWidget(title);

    auto *hint = new QLabel(QStringLiteral("N/A"), page);
    hint->setObjectName(QStringLiteral("pagePlaceholder"));
    layout->addWidget(hint);
    layout->addStretch(1);

    return page;
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("Pulse"));
    setMinimumSize(1024, 640);
    resize(1280, 720);
    buildUi();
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
        QWidget *page = nullptr;
        switch (id) {
        case NavId::Overview: page = new OverviewPage(m_stack); break;
        case NavId::Cpu:      page = new CpuPage(m_stack); break;
        case NavId::Gpu:      page = new GpuPage(m_stack); break;
        case NavId::Memory:   page = new MemoryPage(m_stack); break;
        case NavId::Storage:  page = new StoragePage(m_stack); break;
        case NavId::Network:  page = new NetworkPage(m_stack); break;
        case NavId::Power:    page = new PowerPage(m_stack); break;
        case NavId::Settings: page = new SettingsPage(m_stack); break;
        case NavId::Count:    page = makePlaceholderPage(id, m_stack); break;
        }
        m_stack->addWidget(page);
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
}

NavId MainWindow::currentPage() const
{
    return static_cast<NavId>(m_stack->currentIndex());
}

void MainWindow::setSnapshot(const core::SystemSnapshot &snapshot)
{
    for (int i = 0; i < m_stack->count(); ++i) {
        if (auto *page = qobject_cast<Page *>(m_stack->widget(i))) {
            page->setSnapshot(snapshot);
        }
    }
}

} // namespace pulse::ui

