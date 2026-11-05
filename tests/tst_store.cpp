#include <QtTest>

#include "core/model/SystemSnapshot.h"
#include "core/store/SnapshotStore.h"

namespace {

pulse::core::SystemSnapshot makeSnapshot(qint64 ts, double usage)
{
    pulse::core::SystemSnapshot snapshot;
    snapshot.timestampMs = ts;
    snapshot.cpu.usagePercent = pulse::core::Metric<double>::available(usage);
    return snapshot;
}

} // namespace

class TestStore : public QObject
{
    Q_OBJECT

private slots:
    void startsEmpty();
    void appendKeepsOrder();
    void overflowDropsOldest();
    void latestReturnsNewest();
    void seriesKeepsGapsForUnavailable();
    void emitsSignalOnAppend();
};

void TestStore::startsEmpty()
{
    pulse::core::SnapshotStore store;
    QCOMPARE(store.count(), 0);
    QVERIFY(store.isEmpty());
    QVERIFY(!store.latest().has_value());
    QCOMPARE(store.capacity(), pulse::core::SnapshotStore::kDefaultCapacity);
}

void TestStore::appendKeepsOrder()
{
    pulse::core::SnapshotStore store(10);
    for (int i = 0; i < 5; ++i) {
        store.append(makeSnapshot(i, 10.0 + i));
    }
    QCOMPARE(store.count(), 5);
    const auto &history = store.history();
    for (int i = 0; i < 5; ++i) {
        QCOMPARE(history[static_cast<size_t>(i)].timestampMs, qint64(i));
    }
}

void TestStore::overflowDropsOldest()
{
    pulse::core::SnapshotStore store(3);
    for (int i = 0; i < 10; ++i) {
        store.append(makeSnapshot(i, 50.0));
    }
    QCOMPARE(store.count(), 3);
    QCOMPARE(store.history().front().timestampMs, qint64(7));
    QCOMPARE(store.history().back().timestampMs, qint64(9));
}

void TestStore::latestReturnsNewest()
{
    pulse::core::SnapshotStore store;
    QVERIFY(!store.latest().has_value());
    store.append(makeSnapshot(1, 20.0));
    store.append(makeSnapshot(2, 30.0));
    QVERIFY(store.latest().has_value());
    QCOMPARE(store.latest()->timestampMs, qint64(2));
    QCOMPARE(*store.latest()->cpu.usagePercent.value, 30.0);
}

void TestStore::seriesKeepsGapsForUnavailable()
{
    pulse::core::SnapshotStore store;
    store.append(makeSnapshot(0, 10.0));

    pulse::core::SystemSnapshot missing;
    missing.timestampMs = 1;
    missing.cpu.usagePercent = pulse::core::Metric<double>::unavailable(QStringLiteral("no data"));
    store.append(missing);

    store.append(makeSnapshot(2, 30.0));
    const auto series = store.cpuUsageSeries();
    QCOMPARE(series.size(), std::size_t(3));
    QVERIFY(series[0].has_value());
    QVERIFY(!series[1].has_value());
    QVERIFY(series[2].has_value());
}

void TestStore::emitsSignalOnAppend()
{
    pulse::core::SnapshotStore store;
    QSignalSpy spy(&store, &pulse::core::SnapshotStore::snapshotAppended);
    store.append(makeSnapshot(5, 42.0));
    QCOMPARE(spy.count(), 1);
}

QTEST_MAIN(TestStore)
#include "tst_store.moc"