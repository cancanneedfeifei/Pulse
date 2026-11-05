#include <QtTest>

#include <QApplication>
#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>

#include "ui/NavId.h"
#include "ui/mainwindow/MainWindow.h"
#include "ui/mainwindow/SideNav.h"
#include "ui/theme/Theme.h"

class TestShell : public QObject
{
    Q_OBJECT

private slots:
    void sideNavHasEightItems();
    void sideNavLabelsInFixedOrder();
    void defaultPageIsOverview();
    void showPageSwitchesCurrentPage();
    void clickingNavItemEmitsRequest();
    void topBarShowsDemoChipAndClock();
};

void TestShell::sideNavHasEightItems()
{
    pulse::ui::SideNav nav;
    QCOMPARE(nav.count(), 8);
}

void TestShell::sideNavLabelsInFixedOrder()
{
    pulse::ui::SideNav nav;
    const QStringList expected{
        QStringLiteral("OVERVIEW"), QStringLiteral("CPU"), QStringLiteral("GPU"),
        QStringLiteral("MEMORY"), QStringLiteral("STORAGE"), QStringLiteral("NETWORK"),
        QStringLiteral("POWER"), QStringLiteral("SETTINGS"),
    };
    for (int i = 0; i < expected.size(); ++i) {
        QVERIFY(nav.buttonAt(i) != nullptr);
        QCOMPARE(nav.buttonAt(i)->text(), expected.at(i));
    }
}

void TestShell::defaultPageIsOverview()
{
    pulse::ui::MainWindow window;
    QCOMPARE(window.currentPage(), pulse::ui::NavId::Overview);
}

void TestShell::showPageSwitchesCurrentPage()
{
    pulse::ui::MainWindow window;
    window.showPage(pulse::ui::NavId::Storage);
    QCOMPARE(window.currentPage(), pulse::ui::NavId::Storage);
    window.showPage(pulse::ui::NavId::Power);
    QCOMPARE(window.currentPage(), pulse::ui::NavId::Power);
}

void TestShell::clickingNavItemEmitsRequest()
{
    pulse::ui::SideNav nav;
    nav.show();
    QVERIFY(QTest::qWaitForWindowExposed(&nav));

    QSignalSpy spy(&nav, &pulse::ui::SideNav::navRequested);
    QTest::mouseClick(nav.buttonAt(2), Qt::LeftButton);

    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).value<pulse::ui::NavId>(), pulse::ui::NavId::Gpu);
}

void TestShell::topBarShowsDemoChipAndClock()
{
    qApp->setStyleSheet(pulse::ui::theme::loadStyleSheet());

    pulse::ui::MainWindow window;
    window.resize(1280, 720);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *demo = window.findChild<QLabel *>(QStringLiteral("demoChip"));
    auto *clock = window.findChild<QLabel *>(QStringLiteral("clockLabel"));
    QVERIFY(demo != nullptr);
    QVERIFY(clock != nullptr);
    QCOMPARE(demo->text(), QStringLiteral("DEMO"));
    QVERIFY(!clock->text().isEmpty());
    QVERIFY(demo->isVisible());
    QVERIFY(demo->width() > 0);
    QVERIFY(clock->width() > 0);

    qApp->setStyleSheet(QString());
}

QTEST_MAIN(TestShell)
#include "tst_shell.moc"
