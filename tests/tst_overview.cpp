#include <QtTest>

#include <QSignalSpy>

#include "app/DemoSnapshot.h"
#include "core/model/SystemSnapshot.h"
#include "ui/NavId.h"
#include "ui/pages/OverviewPage.h"
#include "ui/widgets/MetricCard.h"

class TestOverview : public QObject
{
    Q_OBJECT

private slots:
    void hasSixCards();
    void clickingCpuCardRequestsCpuPage();
    void allUnavailableDoesNotCrashAndKeepsCards();
    void unavailablePrimaryRendersNa();
};

void TestOverview::hasSixCards()
{
    pulse::ui::OverviewPage page;
    QCOMPARE(page.cards().size(), std::size_t(6));
}

void TestOverview::clickingCpuCardRequestsCpuPage()
{
    pulse::ui::OverviewPage page;
    page.show();
    QVERIFY(QTest::qWaitForWindowExposed(&page));

    auto *card = page.cards().front();
    QCOMPARE(card->target(), pulse::ui::NavId::Cpu);

    QSignalSpy spy(card, &pulse::ui::MetricCard::navigateRequested);
    QTest::mouseClick(card, Qt::LeftButton);

    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).value<pulse::ui::NavId>(), pulse::ui::NavId::Cpu);
}

void TestOverview::allUnavailableDoesNotCrashAndKeepsCards()
{
    pulse::ui::OverviewPage page;
    page.resize(1200, 600);
    page.show();
    QVERIFY(QTest::qWaitForWindowExposed(&page));

    pulse::core::SystemSnapshot snapshot; // 全部为默认的 Unavailable/Loading
    page.setSnapshot(snapshot);

    for (auto *card : page.cards()) {
        QVERIFY(card != nullptr);
        QVERIFY(card->height() > 0);
    }
    QCOMPARE(page.cards().front()->primaryText(), QStringLiteral("N/A"));
}

void TestOverview::unavailablePrimaryRendersNa()
{
    pulse::ui::OverviewPage page;
    page.setSnapshot(pulse::app::demoSnapshot());
    page.setSnapshot(pulse::core::SystemSnapshot{});
    QCOMPARE(page.cards().front()->primaryText(), QStringLiteral("N/A"));
}

QTEST_MAIN(TestOverview)
#include "tst_overview.moc"
