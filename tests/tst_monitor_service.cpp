#include <QtTest>

#include <atomic>
#include <memory>

#include "app/MonitorService.h"
#include "core/model/SystemSnapshot.h"
#include "core/provider/ICpuProvider.h"
#include "core/provider/IGpuProvider.h"
#include "core/provider/INetworkProvider.h"
#include "core/provider/IPowerProvider.h"
#include "core/provider/IStorageProvider.h"
#include "core/provider/IMemoryProvider.h"

namespace {

class FakeCpuProvider : public pulse::core::ICpuProvider
{
public:
    explicit FakeCpuProvider(bool initOk = true) : m_initOk(initOk) {}

    bool initialize(QString *error) override
    {
        ++m_initCount;
        if (!m_initOk) {
            if (error != nullptr) {
                *error = QStringLiteral("fake init failure");
            }
            return false;
        }
        return true;
    }

    void sample(pulse::core::CpuInfo &out) override
    {
        ++m_samples;
        out.modelName = QStringLiteral("Fake CPU");
        out.physicalCores = 2;
        out.logicalCores = 4;
        out.usagePercent = pulse::core::Metric<double>::available(25.0);
        out.temperatureC = pulse::core::Metric<double>::unavailable(QStringLiteral("fake"));
    }

    QString name() const override { return QStringLiteral("fake"); }

    int samples() const { return m_samples.load(); }

private:
    bool m_initOk;
    std::atomic<int> m_initCount{0};
    std::atomic<int> m_samples{0};
};

class FakeMemoryProvider : public pulse::core::IMemoryProvider
{
public:
    bool initialize(QString *) override { return true; }

    void sample(pulse::core::MemoryInfo &out) override
    {
        out.totalBytes = 16ull * 1024 * 1024 * 1024;
        out.usedBytes = pulse::core::Metric<quint64>::available(8ull * 1024 * 1024 * 1024);
        out.availableBytes = pulse::core::Metric<quint64>::available(8ull * 1024 * 1024 * 1024);
        out.usagePercent = pulse::core::Metric<double>::available(50.0);
    }

    QString name() const override { return QStringLiteral("fake"); }
};

} // namespace

class TestMonitorService : public QObject
{
    Q_OBJECT

private slots:
    void startEmitsSnapshots();
    void stopIsIdempotent();
    void intervalIsStored();
    void failingProviderEmitsFailure();
};

void TestMonitorService::startEmitsSnapshots()
{
    auto *cpu = new FakeCpuProvider();
    pulse::app::MonitorService service(std::unique_ptr<pulse::core::ICpuProvider>(cpu),
                                       std::make_unique<FakeMemoryProvider>(), std::unique_ptr<pulse::core::IGpuProvider>(), std::unique_ptr<pulse::core::IStorageProvider>(), std::unique_ptr<pulse::core::INetworkProvider>(), std::unique_ptr<pulse::core::IPowerProvider>());
    service.setIntervalMs(100);

    QSignalSpy spy(&service, &pulse::app::MonitorService::snapshotReady);
    service.start();
    QVERIFY(service.isRunning());

    QTRY_VERIFY_WITH_TIMEOUT(spy.count() >= 3, 5000);

    service.stop();
    QVERIFY(!service.isRunning());

    const int samplesBefore = cpu->samples();
    QTest::qWait(300);
    QCOMPARE(cpu->samples(), samplesBefore); // 停止后不再采样

    QVERIFY(spy.count() >= 3);
    const auto first = spy.at(0).at(0).value<pulse::core::SystemSnapshot>();
    QCOMPARE(first.cpu.modelName, QStringLiteral("Fake CPU"));
    QVERIFY(first.timestampMs > 0);
    QVERIFY(first.memory.usagePercent.value.has_value());
}

void TestMonitorService::stopIsIdempotent()
{
    pulse::app::MonitorService service(std::make_unique<FakeCpuProvider>(),
                                       std::make_unique<FakeMemoryProvider>(), std::unique_ptr<pulse::core::IGpuProvider>(), std::unique_ptr<pulse::core::IStorageProvider>(), std::unique_ptr<pulse::core::INetworkProvider>(), std::unique_ptr<pulse::core::IPowerProvider>());
    service.stop();
    service.stop();
    service.start();
    service.stop();
    service.stop();
    QVERIFY(!service.isRunning());
}

void TestMonitorService::intervalIsStored()
{
    pulse::app::MonitorService service(std::make_unique<FakeCpuProvider>(),
                                       std::make_unique<FakeMemoryProvider>(), std::unique_ptr<pulse::core::IGpuProvider>(), std::unique_ptr<pulse::core::IStorageProvider>(), std::unique_ptr<pulse::core::INetworkProvider>(), std::unique_ptr<pulse::core::IPowerProvider>());
    QCOMPARE(service.intervalMs(), 1000);
    service.setIntervalMs(2000);
    QCOMPARE(service.intervalMs(), 2000);
}

void TestMonitorService::failingProviderEmitsFailure()
{
    pulse::app::MonitorService service(std::make_unique<FakeCpuProvider>(false),
                                       std::make_unique<FakeMemoryProvider>(), std::unique_ptr<pulse::core::IGpuProvider>(), std::unique_ptr<pulse::core::IStorageProvider>(), std::unique_ptr<pulse::core::INetworkProvider>(), std::unique_ptr<pulse::core::IPowerProvider>());
    QSignalSpy spy(&service, &pulse::app::MonitorService::samplingFailed);
    service.start();
    QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 5000);
    QCOMPARE(spy.at(0).at(0).toString(), QStringLiteral("fake init failure"));
    service.stop();
}

QTEST_MAIN(TestMonitorService)
#include "tst_monitor_service.moc"