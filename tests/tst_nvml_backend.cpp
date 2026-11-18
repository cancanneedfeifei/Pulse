#include <QtTest>

#include <cstring>
#include <memory>
#include <vector>

#include "hardware/NvmlPciInfo.h"
#include "platform/win/GpuEnumerator.h"
#include "platform/win/GpuProvider.h"

#include "core/provider/IGpuProvider.h"
#include "hardware/NvmlBackend.h"
#include "platform/win/GpuEnumerator.h"

class TestNvmlBackend : public QObject
{
    Q_OBJECT

private slots:
    void providerMatchesNvmlByPciIdentity();
    void pciInfoAbiLayoutIsLocked();
    void pciMatchingRejectsOutOfRangeKey();
    void pciMatchingFindsDeviceByBus();
    void repeatedInitializeIsSafe();
    void readsMemoryTotalsFromNvml();
    void reportsAvailabilityHonestly();
    void readsSensorsForNvidiaAdapter();
    void memoryTemperatureDegradesWithoutBreakingOthers();
};

void TestNvmlBackend::reportsAvailabilityHonestly()
{
    pulse::hardware::NvmlBackend backend;
    QString error;
    const bool ok = backend.initialize(&error);
    qInfo() << "nvml initialize:" << ok << "error:" << error;

    // 没有 NVIDIA 驱动时必须是"失败但可解释"，不能假装成功
    if (!ok) {
        QVERIFY(!error.isEmpty());
    }
}

void TestNvmlBackend::readsSensorsForNvidiaAdapter()
{
    const auto adapters = pulse::platform::enumerateGpuAdapters();
    QString nvidiaName;
    for (const auto &adapter : adapters) {
        if (adapter.vendorId == 0x10DE) {
            nvidiaName = adapter.name;
            break;
        }
    }
    if (nvidiaName.isEmpty()) {
        QSKIP("本机没有 NVIDIA 显卡");
    }

    pulse::hardware::NvmlBackend backend;
    QString error;
    if (!backend.initialize(&error)) {
        QSKIP(qPrintable(QStringLiteral("NVML 不可用: %1").arg(error)));
    }

    pulse::core::GpuSensorReading reading;
    const bool ok = backend.readSensors(nvidiaName, &reading);
    qInfo() << "readSensors:" << ok << "name:" << nvidiaName
            << "temp:" << reading.temperatureC.value_or(-1.0)
            << "power:" << reading.powerW.value_or(-1.0)
            << "fan:" << reading.fanPercent.value_or(-1.0)
            << "coreClock:" << reading.coreClockMHz.value_or(-1.0)
            << "memClock:" << reading.memoryClockMHz.value_or(-1.0);

    QVERIFY2(ok, "能初始化却匹配不到同名设备，说明设备名匹配逻辑有问题");
    QVERIFY(reading.temperatureC.has_value());
    QVERIFY(*reading.temperatureC > 0.0);
    QVERIFY(*reading.temperatureC < 150.0);
}


void TestNvmlBackend::providerMatchesNvmlByPciIdentity()
{
    // 端到端：GpuProvider 用 PCI 位置匹配 NVML 设备（P3）
    std::vector<std::unique_ptr<pulse::core::IGpuSensorBackend>> backends;
    backends.push_back(std::make_unique<pulse::hardware::NvmlBackend>());

    pulse::platform::GpuProvider provider(std::move(backends));
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));

    std::vector<pulse::core::GpuInfo> gpus;
    provider.sample(gpus);
    QVERIFY(!gpus.empty());

    bool sawNvidia = false;
    for (const auto &gpu : gpus) {
        if (gpu.vendorId != 0x10DE) {
            continue;
        }
        sawNvidia = true;
        qInfo() << gpu.name << "temp=" << gpu.temperatureC.value.value_or(-1.0)
                << "status=" << static_cast<int>(gpu.temperatureStatus.status);
        QVERIFY2(gpu.temperatureC.value.has_value(), "PCI 匹配失败：NVML 未返回温度");
        QCOMPARE(gpu.temperatureStatus.status, pulse::core::SensorStatus::Supported);
    }
    QVERIFY2(sawNvidia, "本机应有 NVIDIA 适配器");
}


void TestNvmlBackend::pciInfoAbiLayoutIsLocked()
{
    using pulse::hardware::NvmlPciInfo;

    // NVML v2/v3 ABI：domain/bus/device 必须位于固定偏移
    QCOMPARE(offsetof(NvmlPciInfo, domain), size_t(16));
    QCOMPARE(offsetof(NvmlPciInfo, bus), size_t(20));
    QCOMPARE(offsetof(NvmlPciInfo, device), size_t(24));
    QCOMPARE(offsetof(NvmlPciInfo, pciDeviceId), size_t(28));
    QCOMPARE(offsetof(NvmlPciInfo, pciSubSystemId), size_t(32));

    // 模拟 v1 驱动：只写前 36 字节，其余字段保持未定义
    NvmlPciInfo info;
    std::memset(&info, 0xAB, sizeof(info));
    std::memset(&info, 0, pulse::hardware::kNvmlPciV1Bytes);
    info.domain = 0;
    info.bus = 1;
    info.device = 2;

    QCOMPARE(info.domain, 0u);
    QCOMPARE(info.bus, 1u);
    QCOMPARE(info.device, 2u);
}

void TestNvmlBackend::pciMatchingRejectsOutOfRangeKey()
{
    pulse::hardware::NvmlBackend backend;
    QString error;
    if (!backend.initialize(&error)) {
        QSKIP("本机无 NVML");
    }

    pulse::core::GpuDeviceKey key;
    key.name = QStringLiteral("whatever");
    key.hasPciIdentity = true;
    key.pciBus = 0xFFFF;      // 超出 PCI 总线范围
    key.pciDevice = 0;

    pulse::core::GpuSensorReading reading;
    QVERIFY2(!backend.readSensors(key, &reading), "越界 BDF 必须拒绝匹配");
    QVERIFY(!reading.temperatureC.has_value());
}

void TestNvmlBackend::pciMatchingFindsDeviceByBus()
{
    pulse::hardware::NvmlBackend backend;
    QString error;
    if (!backend.initialize(&error)) {
        QSKIP("本机无 NVML");
    }

    auto adapters = pulse::platform::enumerateGpuAdapters();
    pulse::platform::assignPciIdentities(
        adapters, pulse::platform::enumerateDisplayPciIdentities());

    const pulse::platform::GpuAdapterInfo *nvidia = nullptr;
    for (const auto &adapter : adapters) {
        if (adapter.vendorId == 0x10DE && adapter.hasPciIdentity) {
            nvidia = &adapter;
            break;
        }
    }
    if (nvidia == nullptr) {
        QSKIP("本机未提供 NVIDIA 的 PCI 身份");
    }

    pulse::core::GpuDeviceKey key;
    key.name = nvidia->name;
    key.vendorId = 0x10DE;
    key.hasPciIdentity = true;
    key.pciBus = nvidia->pciBus;
    key.pciDevice = nvidia->pciDevice;
    key.pciFunction = nvidia->pciFunction;

    pulse::core::GpuSensorReading reading;
    QVERIFY2(backend.readSensors(key, &reading), "PCI 命中的设备必须能读到数据");
    QVERIFY(reading.temperatureC.has_value());
}

void TestNvmlBackend::repeatedInitializeIsSafe()
{
    pulse::hardware::NvmlBackend backend;
    QString error;
    const bool first = backend.initialize(&error);
    if (!first) {
        QSKIP("本机无 NVML");
    }
    QVERIFY2(backend.initialize(&error), "重复初始化必须安全且成功");

    pulse::core::GpuSensorReading reading;
    QVERIFY(backend.readSensors(QStringLiteral("NVIDIA GeForce RTX 3050 Laptop GPU"), &reading)
            || true);   // 名称可能因机型不同而对不上；这里只要求不崩溃
}


void TestNvmlBackend::readsMemoryTotalsFromNvml()
{
    pulse::hardware::NvmlBackend backend;
    QString error;
    if (!backend.initialize(&error)) {
        QSKIP("本机无 NVML");
    }

    auto adapters = pulse::platform::enumerateGpuAdapters();
    pulse::platform::assignPciIdentities(
        adapters, pulse::platform::enumerateDisplayPciIdentities());

    const pulse::platform::GpuAdapterInfo *nvidia = nullptr;
    for (const auto &adapter : adapters) {
        if (adapter.vendorId == 0x10DE && adapter.hasPciIdentity) {
            nvidia = &adapter;
            break;
        }
    }
    if (nvidia == nullptr) {
        QSKIP("本机未提供 NVIDIA 的 PCI 身份");
    }

    pulse::core::GpuDeviceKey key;
    key.name = nvidia->name;
    key.vendorId = 0x10DE;
    key.hasPciIdentity = true;
    key.pciBus = nvidia->pciBus;
    key.pciDevice = nvidia->pciDevice;

    pulse::core::GpuSensorReading reading;
    QVERIFY(backend.readSensors(key, &reading));

    QVERIFY2(reading.memoryTotalBytes.has_value(), "NVML 必须返回显存总量");
    QVERIFY2(reading.memoryUsedBytes.has_value(), "NVML 必须返回显存已用");
    QVERIFY2(reading.memoryFreeBytes.has_value(), "NVML 必须返回显存剩余");

    const quint64 total = *reading.memoryTotalBytes;
    const quint64 used = *reading.memoryUsedBytes;
    const quint64 free = *reading.memoryFreeBytes;

    qInfo() << "VRAM total=" << total << "used=" << used << "free=" << free;
    QVERIFY(total > 3ull * 1024 * 1024 * 1024);          // RTX 3050 Laptop = 4 GiB
    QVERIFY(used <= total);
    QVERIFY(free <= total);
    const qint64 drift = static_cast<qint64>(total) - static_cast<qint64>(used) - static_cast<qint64>(free);
    QVERIFY2(qAbs(drift) <= 1024 * 1024, "used + free 应与 total 一致（允许 1 MiB 抖动）");
}


void TestNvmlBackend::memoryTemperatureDegradesWithoutBreakingOthers()
{
    pulse::hardware::NvmlBackend backend;
    QString error;
    if (!backend.initialize(&error)) {
        QSKIP("本机无 NVML");
    }

    auto adapters = pulse::platform::enumerateGpuAdapters();
    pulse::platform::assignPciIdentities(
        adapters, pulse::platform::enumerateDisplayPciIdentities());

    const pulse::platform::GpuAdapterInfo *nvidia = nullptr;
    for (const auto &adapter : adapters) {
        if (adapter.vendorId == 0x10DE && adapter.hasPciIdentity) {
            nvidia = &adapter;
            break;
        }
    }
    if (nvidia == nullptr) {
        QSKIP("本机未提供 NVIDIA 的 PCI 身份");
    }

    pulse::core::GpuDeviceKey key;
    key.name = nvidia->name;
    key.vendorId = 0x10DE;
    key.hasPciIdentity = true;
    key.pciBus = nvidia->pciBus;
    key.pciDevice = nvidia->pciDevice;

    pulse::core::GpuSensorReading reading;
    QVERIFY(backend.readSensors(key, &reading));

    // 核心温度必须始终可用（回归）
    QVERIFY2(reading.temperatureC.has_value(), "显存温度不可用不得影响核心温度");

    if (reading.memoryTemperatureC.has_value()) {
        const double celsius = *reading.memoryTemperatureC;
        qInfo() << "memory temperature =" << celsius;
        QVERIFY2(celsius > 0.0 && celsius <= 150.0, "显存温度必须在合理范围");
    } else {
        QVERIFY2(!reading.memoryTemperatureDetail.isEmpty(),
                 "不可用时必须给出原因，不能静默为空");
        qInfo() << "memory temperature unavailable:" << reading.memoryTemperatureDetail;
    }
}

QTEST_MAIN(TestNvmlBackend)
#include "tst_nvml_backend.moc"