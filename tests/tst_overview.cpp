#include <QtTest>

#include <QSignalSpy>

#include "core/model/SystemSnapshot.h"
#include "ui/NavId.h"
#include "ui/pages/OverviewPage.h"
#include "ui/widgets/MetricCard.h"
#include "ui/widgets/HardwareVisual.h"

namespace {

pulse::core::SystemSnapshot sampleSnapshot()
{
    pulse::core::SystemSnapshot snapshot;
    snapshot.cpu.modelName = QStringLiteral("Test CPU");
    snapshot.cpu.physicalCores = 4;
    snapshot.cpu.logicalCores = 8;
    snapshot.cpu.usagePercent = pulse::core::Metric<double>::available(30.0);
    snapshot.cpu.temperatureC = pulse::core::Metric<double>::unavailable(QStringLiteral("n/a"));
    snapshot.memory.totalBytes = 16ull * 1024 * 1024 * 1024;
    snapshot.memory.usedBytes = pulse::core::Metric<quint64>::available(8ull * 1024 * 1024 * 1024);
    snapshot.memory.usagePercent = pulse::core::Metric<double>::available(50.0);
    return snapshot;
}

} // namespace

class TestOverview : public QObject
{
    Q_OBJECT

private slots:
    void hasSixCards();
    void clickingCpuCardRequestsCpuPage();
    void allUnavailableDoesNotCrashAndKeepsCards();
    void unavailablePrimaryRendersNa();
    void allCardsHaveHardwareIllustrations();
    void cardsFitMinimumWindowWidth();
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
    page.setSnapshot(sampleSnapshot());
    page.setSnapshot(pulse::core::SystemSnapshot{});
    QCOMPARE(page.cards().front()->primaryText(), QStringLiteral("N/A"));
}

void TestOverview::allCardsHaveHardwareIllustrations()
{
    pulse::ui::OverviewPage page;
    const auto cards = page.cards();
    for (auto *card : cards) {
        QCOMPARE(card->findChildren<pulse::ui::HardwareVisual *>().size(), 1);
    }
}

void TestOverview::cardsFitMinimumWindowWidth()
{
    pulse::ui::OverviewPage page;
    page.resize(1024, 640);
    page.show();
    QVERIFY(QTest::qWaitForWindowExposed(&page));
    for (auto *card : page.cards()) {
        QVERIFY(card->width() > 0);
        QVERIFY(card->height() > 0);
        QVERIFY(card->geometry().right() < page.width());
    }
}

QTEST_MAIN(TestOverview)
#include "tst_overview.moc"
