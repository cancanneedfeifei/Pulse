#include <QtTest>

#include <vector>

#include "platform/win/GpuEngineAggregator.h"
#include "platform/win/GpuEnumerator.h"
#include "platform/win/GpuPdhSource.h"

class TestGpuPdhSource : public QObject
{
    Q_OBJECT

private slots:
    void samplesRealAdapters();
};

void TestGpuPdhSource::samplesRealAdapters()
{
    const auto adapters = pulse::platform::enumerateGpuAdapters();
    QVERIFY(!adapters.empty());

    pulse::platform::GpuPdhSource source;
    QString error;
    QVERIFY2(source.initialize(adapters, &error), qPrintable(error));

    // 引擎实例集合会随进程变化，多采几轮让计数器稳定
    std::vector<pulse::platform::GpuEngineSample> engines;
    bool gotData = false;
    for (int i = 0; i < 6 && !gotData; ++i) {
        QTest::qWait(600);
        QString sampleError;
        if (source.sample(&engines, &sampleError)) {
            gotData = true;
        }
    }

    for (const auto &adapter : adapters) {
        const auto usage = pulse::platform::aggregateGpuUsage(engines, adapter.luidLow, adapter.luidHigh);
        const auto vram = source.dedicatedUsage(adapter.luidLow, adapter.luidHigh);
        qInfo() << adapter.name
                << "engines:" << engines.size()
                << "usage:" << (usage.has_value() ? *usage : -1.0)
                << "dedicated:" << (vram.has_value() ? static_cast<double>(*vram) / (1024.0 * 1024.0) : -1.0) << "MB";

        if (usage.has_value()) {
            QVERIFY(*usage >= 0.0);
            QVERIFY(*usage <= 100.0);
        }
        if (vram.has_value()) {
            QVERIFY(*vram <= adapter.dedicatedVideoMemory + 64ull * 1024 * 1024);
        }
    }

    QVERIFY2(gotData, "多轮采样后仍未拿到有效的 GPU Engine 数据");
}

QTEST_MAIN(TestGpuPdhSource)
#include "tst_gpu_pdh_source.moc"