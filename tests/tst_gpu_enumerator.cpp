#include <QtTest>

#include "platform/win/GpuEnumerator.h"

class TestGpuEnumerator : public QObject
{
    Q_OBJECT

private slots:
    void enumeratesAtLeastOneAdapter();
    void adaptersHaveStableIdentity();
    void vendorNamesAreMapped();
};

void TestGpuEnumerator::enumeratesAtLeastOneAdapter()
{
    const auto adapters = pulse::platform::enumerateGpuAdapters();
    QVERIFY2(!adapters.empty(), "DXGI 至少应枚举到一块硬件适配器");

    for (const auto &adapter : adapters) {
        qInfo() << adapter.name
                << pulse::platform::gpuVendorName(adapter.vendorId)
                << adapter.dedicatedVideoMemory << "bytes"
                << adapter.pdhLuidPrefix();
        QVERIFY(!adapter.name.isEmpty());
        QVERIFY(adapter.vendorId != 0);
        // 软件适配器必须被过滤掉
        QVERIFY(!adapter.name.contains(QStringLiteral("Basic Render"), Qt::CaseInsensitive));
    }
}

void TestGpuEnumerator::adaptersHaveStableIdentity()
{
    const auto first = pulse::platform::enumerateGpuAdapters();
    const auto second = pulse::platform::enumerateGpuAdapters();
    QCOMPARE(first.size(), second.size());
    for (size_t i = 0; i < first.size(); ++i) {
        QCOMPARE(first[i].luidLow, second[i].luidLow);
        QCOMPARE(first[i].luidHigh, second[i].luidHigh);
        QCOMPARE(first[i].name, second[i].name);
    }
}

void TestGpuEnumerator::vendorNamesAreMapped()
{
    QCOMPARE(pulse::platform::gpuVendorName(0x10DE), QStringLiteral("NVIDIA"));
    QCOMPARE(pulse::platform::gpuVendorName(0x8086), QStringLiteral("Intel"));
    QCOMPARE(pulse::platform::gpuVendorName(0x1002), QStringLiteral("AMD"));
    QCOMPARE(pulse::platform::gpuVendorName(0xFFFF), QStringLiteral("Unknown"));
}

QTEST_MAIN(TestGpuEnumerator)
#include "tst_gpu_enumerator.moc"