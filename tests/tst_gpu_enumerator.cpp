#include <QtTest>

#include <optional>

#include "core/model/SystemSnapshot.h"
#include "platform/win/GpuEnumerator.h"
#include "platform/win/GpuProvider.h"

class TestGpuEnumerator : public QObject
{
    Q_OBJECT

private slots:
    void enumeratesAtLeastOneAdapter();
    void adaptersHaveStableIdentity();
    void vendorNamesAreMapped();
    void classifiesGpuTypes();
    void detectsAdapterTypesOnThisMachine();
    void providerExposesTypeAndSensorStatus();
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

void TestGpuEnumerator::classifiesGpuTypes()
{
    using pulse::core::GpuType;
    using pulse::platform::gpuTypeForAdapter;

    QCOMPARE(gpuTypeForAdapter(0x10DE, QStringLiteral("NVIDIA GeForce RTX 3050 Laptop GPU")), GpuType::Discrete);
    QCOMPARE(gpuTypeForAdapter(0x8086, QStringLiteral("Intel(R) UHD Graphics")), GpuType::Integrated);
    QCOMPARE(gpuTypeForAdapter(0x8086, QStringLiteral("Intel(R) Iris(R) Xe Graphics")), GpuType::Integrated);
    QCOMPARE(gpuTypeForAdapter(0x8086, QStringLiteral("Intel(R) Arc(TM) A770 Graphics")), GpuType::Discrete);
    QCOMPARE(gpuTypeForAdapter(0x1002, QStringLiteral("AMD Radeon RX 6800 XT")), GpuType::Discrete);
    QCOMPARE(gpuTypeForAdapter(0x1002, QStringLiteral("AMD Radeon(TM) Graphics")), GpuType::Integrated);
    QCOMPARE(gpuTypeForAdapter(0x9999, QStringLiteral("Mystery Adapter")), GpuType::Unknown);
}

void TestGpuEnumerator::detectsAdapterTypesOnThisMachine()
{
    const auto adapters = pulse::platform::enumerateGpuAdapters();
    QVERIFY(!adapters.empty());

    int intelIntegrated = 0;
    int nvidiaDiscrete = 0;
    for (const auto &adapter : adapters) {
        const auto type = pulse::platform::gpuTypeForAdapter(adapter.vendorId, adapter.name);
        qInfo() << adapter.name << "type=" << static_cast<int>(type)
                << "dedicated=" << adapter.dedicatedVideoMemory
                << "shared=" << adapter.sharedSystemMemory;
        QVERIFY(adapter.sharedSystemMemory > 0);

        if (adapter.vendorId == 0x8086 && adapter.name.contains(QStringLiteral("UHD"))) {
            QCOMPARE(type, pulse::core::GpuType::Integrated);
            ++intelIntegrated;
        }
        if (adapter.vendorId == 0x10DE) {
            QCOMPARE(type, pulse::core::GpuType::Discrete);
            ++nvidiaDiscrete;
        }
    }
    QVERIFY2(intelIntegrated > 0, "本机应识别到 Intel 核显为 Integrated");
    QVERIFY2(nvidiaDiscrete > 0, "本机应识别到 NVIDIA 独显为 Discrete");
}

void TestGpuEnumerator::providerExposesTypeAndSensorStatus()
{
    pulse::platform::GpuProvider provider(nullptr);
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));

    std::vector<pulse::core::GpuInfo> gpus;
    provider.sample(gpus);
    QVERIFY(!gpus.empty());

    for (const auto &gpu : gpus) {
        qInfo() << gpu.name << "type=" << static_cast<int>(gpu.type)
                << "usageStatus=" << static_cast<int>(gpu.usageStatus.status)
                << "tempStatus=" << static_cast<int>(gpu.temperatureStatus.status)
                << "memStatus=" << static_cast<int>(gpu.memoryStatus.status);

        QVERIFY(gpu.vendorId != 0);
        QVERIFY(gpu.type != pulse::core::GpuType::Unknown);

        // 无厂商后端时：温度必须 Unavailable 且无值（不得为 0 或伪装成 Unsupported）
        QVERIFY(!gpu.temperatureC.value.has_value());
        QCOMPARE(gpu.temperatureStatus.status, pulse::core::SensorStatus::Unavailable);

        // 状态必须与数值一致
        QCOMPARE(gpu.usageStatus.status,
                 gpu.usagePercent.value.has_value() ? pulse::core::SensorStatus::Supported
                                                    : pulse::core::SensorStatus::Unavailable);
        QVERIFY(gpu.sharedMemoryLimitBytes.value.has_value());
        QCOMPARE(*gpu.sharedMemoryLimitBytes.value > 0, true);
        QVERIFY(!gpu.sharedMemoryUsedBytes.value.has_value());
    }
}

QTEST_MAIN(TestGpuEnumerator)
#include "tst_gpu_enumerator.moc"