#include <QtTest>

#include <optional>

#include "core/model/SystemSnapshot.h"
#include "platform/win/GpuEnumerator.h"
#include <memory>
#include <vector>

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
    void vendorOrdinalsDistinguishSameVendor();
    void mergesOneBackendPerVendor();
    void failedBackendKeepsGenericData();
    void registrationOrderWinsForSameVendor();
    void pciIdentityAssignedOnlyWhenUnique();
    void providerPassesPciIdentityToBackend();
    void identityMatrixCoversEdgeCases();
    void backendReadFailureIsIsolated();
    void providerInitializeIsIdempotent();
    void providerMapsMemoryTemperatureFromVendor();
    void providerRejectsInvalidMemoryTemperature();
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


namespace {

class FakeBackend final : public pulse::core::IGpuSensorBackend
{
public:
    FakeBackend(quint32 vendor, double temperature, bool initOk = true)
        : m_vendor(vendor)
        , m_temperature(temperature)
        , m_initOk(initOk)
    {
    }

    void setMemoryTemperature(const std::optional<double> &value)
    {
        m_memoryTemperature = value;
    }

    bool initialize(QString *error) override
    {
        if (!m_initOk) {
            if (error != nullptr) {
                *error = QStringLiteral("fake init failure");
            }
            return false;
        }
        return true;
    }

    quint32 vendorId() const override { return m_vendor; }

    bool readSensors(const QString &, pulse::core::GpuSensorReading *out) override
    {
        return readSensors(pulse::core::GpuDeviceKey{}, out);
    }

    bool readSensors(const pulse::core::GpuDeviceKey &, pulse::core::GpuSensorReading *out) override
    {
        if (out == nullptr) {
            return false;
        }
        out->temperatureC = m_temperature;
        out->memoryTemperatureC = m_memoryTemperature;
        out->detail = QStringLiteral("fake backend");
        return true;
    }

    QString name() const override { return QStringLiteral("fake"); }

private:
    quint32 m_vendor = 0;
    double m_temperature = 0.0;
    std::optional<double> m_memoryTemperature;
    bool m_initOk = true;
};

} // namespace

void TestGpuEnumerator::vendorOrdinalsDistinguishSameVendor()
{
    std::vector<pulse::platform::GpuAdapterInfo> adapters(3);
    adapters[0].vendorId = 0x10DE;
    adapters[1].vendorId = 0x10DE;
    adapters[2].vendorId = 0x8086;

    const auto ordinals = pulse::platform::vendorOrdinals(adapters);
    QCOMPARE(ordinals.size(), size_t(3));
    QCOMPARE(ordinals[0], 0);
    QCOMPARE(ordinals[1], 1);   // 同厂商第二块 → 序号 1，不会被当成同一块
    QCOMPARE(ordinals[2], 0);
}

void TestGpuEnumerator::mergesOneBackendPerVendor()
{
    std::vector<std::unique_ptr<pulse::core::IGpuSensorBackend>> backends;
    backends.push_back(std::make_unique<FakeBackend>(0x10DE, 55.0));
    backends.push_back(std::make_unique<FakeBackend>(0x8086, 42.0));

    pulse::platform::GpuProvider provider(std::move(backends));
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));

    std::vector<pulse::core::GpuInfo> gpus;
    provider.sample(gpus);
    QVERIFY(!gpus.empty());

    int nvidia = 0;
    int intel = 0;
    for (const auto &gpu : gpus) {
        if (gpu.vendorId == 0x10DE) {
            ++nvidia;
            QVERIFY(gpu.temperatureC.value.has_value());
            QCOMPARE(*gpu.temperatureC.value, 55.0);
            QCOMPARE(gpu.temperatureStatus.status, pulse::core::SensorStatus::Supported);
        } else if (gpu.vendorId == 0x8086) {
            ++intel;
            QVERIFY(gpu.temperatureC.value.has_value());
            QCOMPARE(*gpu.temperatureC.value, 42.0);   // 各自的后端，不串数据
        }
    }
    QCOMPARE(nvidia, 1);
    QCOMPARE(intel, 1);
}

void TestGpuEnumerator::failedBackendKeepsGenericData()
{
    std::vector<std::unique_ptr<pulse::core::IGpuSensorBackend>> backends;
    backends.push_back(std::make_unique<FakeBackend>(0x10DE, 55.0, false));   // 初始化失败
    backends.push_back(std::make_unique<FakeBackend>(0x8086, 42.0));

    pulse::platform::GpuProvider provider(std::move(backends));
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));

    std::vector<pulse::core::GpuInfo> gpus;
    provider.sample(gpus);
    QVERIFY(!gpus.empty());

    for (const auto &gpu : gpus) {
        // 通用数据仍然可用
        QVERIFY(gpu.vramTotalBytes.value.has_value());
        QVERIFY(gpu.sharedMemoryLimitBytes.value.has_value());
        QVERIFY(gpu.type != pulse::core::GpuType::Unknown);
        if (gpu.vendorId == 0x10DE) {
            QVERIFY2(!gpu.temperatureC.value.has_value(), "失败的后端不得伪造温度");
            QCOMPARE(gpu.temperatureStatus.status, pulse::core::SensorStatus::Unavailable);
        }
        if (gpu.vendorId == 0x8086) {
            QVERIFY(gpu.temperatureC.value.has_value());   // 另一个后端不受影响
        }
    }
}

void TestGpuEnumerator::registrationOrderWinsForSameVendor()
{
    std::vector<std::unique_ptr<pulse::core::IGpuSensorBackend>> backends;
    backends.push_back(std::make_unique<FakeBackend>(0x10DE, 11.0));   // 先注册
    backends.push_back(std::make_unique<FakeBackend>(0x10DE, 22.0));   // 后注册

    pulse::platform::GpuProvider provider(std::move(backends));
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));

    std::vector<pulse::core::GpuInfo> gpus;
    provider.sample(gpus);
    for (const auto &gpu : gpus) {
        if (gpu.vendorId == 0x10DE && gpu.temperatureC.value.has_value()) {
            QCOMPARE(*gpu.temperatureC.value, 11.0);   // 注册顺序优先
        }
    }
}


void TestGpuEnumerator::pciIdentityAssignedOnlyWhenUnique()
{
    using pulse::platform::DisplayPciIdentity;
    using pulse::platform::GpuAdapterInfo;

    GpuAdapterInfo card;
    card.vendorId = 0x10DE;
    card.deviceId = 0x25A2;
    card.subSysId = 0x50151558;

    // 两块同型号同子系统：无法区分 → 不得猜，保持身份未知
    std::vector<GpuAdapterInfo> twins{card, card};
    std::vector<DisplayPciIdentity> twinIds;
    twinIds.push_back(DisplayPciIdentity{0x10DE, 0x25A2, 0x50151558, 1, 0, 0});
    twinIds.push_back(DisplayPciIdentity{0x10DE, 0x25A2, 0x50151558, 2, 0, 0});
    pulse::platform::assignPciIdentities(twins, twinIds);
    QVERIFY2(!twins[0].hasPciIdentity, "同型号多卡不得被猜测分配");
    QVERIFY2(!twins[1].hasPciIdentity, "同型号多卡不得被猜测分配");

    // 唯一命中 → 正常赋值
    std::vector<GpuAdapterInfo> single{card};
    std::vector<DisplayPciIdentity> singleId;
    singleId.push_back(DisplayPciIdentity{0x10DE, 0x25A2, 0x50151558, 1, 0, 0});
    pulse::platform::assignPciIdentities(single, singleId);
    QVERIFY(single[0].hasPciIdentity);
    QCOMPARE(single[0].pciBus, 1u);

    // 三元组不匹配 → 不赋值
    std::vector<GpuAdapterInfo> other{card};
    std::vector<DisplayPciIdentity> otherId;
    otherId.push_back(DisplayPciIdentity{0x10DE, 0x25A2, 0x11111111, 3, 0, 0});
    pulse::platform::assignPciIdentities(other, otherId);
    QVERIFY(!other[0].hasPciIdentity);
}

void TestGpuEnumerator::providerPassesPciIdentityToBackend()
{
    auto adapters = pulse::platform::enumerateGpuAdapters();
    // 身份是在 Provider 初始化时分配的；测试里显式执行同样的两步
    pulse::platform::assignPciIdentities(
        adapters, pulse::platform::enumerateDisplayPciIdentities());

    bool anyWithPci = false;
    for (const auto &adapter : adapters) {
        qInfo() << adapter.name << "pci=" << adapter.hasPciIdentity
                << adapter.pciBus << adapter.pciDevice << adapter.pciFunction;
        if (adapter.hasPciIdentity) {
            anyWithPci = true;
        }
    }
    if (!anyWithPci) {
        QSKIP("本机 SetupAPI 未提供 PCI 位置（身份未知，按名称降级）");
    }

    struct RecordingBackend final : public pulse::core::IGpuSensorBackend
    {
        quint32 vendor = 0;
        double value = 0.0;
        pulse::core::GpuDeviceKey lastKey;
        bool called = false;

        bool initialize(QString *) override { return true; }
        quint32 vendorId() const override { return vendor; }
        bool readSensors(const QString &, pulse::core::GpuSensorReading *) override { return false; }
        bool readSensors(const pulse::core::GpuDeviceKey &key,
                         pulse::core::GpuSensorReading *out) override
        {
            lastKey = key;
            called = true;
            if (!key.hasPciIdentity || out == nullptr) {
                return false;
            }
            out->temperatureC = value;
            out->detail = QStringLiteral("recording backend");
            return true;
        }
        QString name() const override { return QStringLiteral("recording"); }
    };

    auto backend = std::make_unique<RecordingBackend>();
    backend->vendor = 0x10DE;
    backend->value = 47.0;
    RecordingBackend *observed = backend.get();

    std::vector<std::unique_ptr<pulse::core::IGpuSensorBackend>> backends;
    backends.push_back(std::move(backend));

    pulse::platform::GpuProvider provider(std::move(backends));
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));

    std::vector<pulse::core::GpuInfo> gpus;
    provider.sample(gpus);
    QVERIFY(observed->called);
    QVERIFY2(observed->lastKey.hasPciIdentity, "有 PCI 身份时必须传递给后端");
    QVERIFY(observed->lastKey.vendorId == 0x10DE);
    QVERIFY(observed->lastKey.pciBus <= 255);
}


void TestGpuEnumerator::identityMatrixCoversEdgeCases()
{
    using pulse::platform::DisplayPciIdentity;
    using pulse::platform::GpuAdapterInfo;

    // 1) 同型号 + 同 SubSysId：无法区分 → 不分配
    {
        GpuAdapterInfo card;
        card.vendorId = 0x10DE;
        card.deviceId = 0x25A2;
        card.subSysId = 0x50151558;
        std::vector<GpuAdapterInfo> cards{card, card};
        std::vector<DisplayPciIdentity> ids{
            DisplayPciIdentity{0x10DE, 0x25A2, 0x50151558, 1, 0, 0},
            DisplayPciIdentity{0x10DE, 0x25A2, 0x50151558, 2, 0, 0}};
        pulse::platform::assignPciIdentities(cards, ids);
        QVERIFY(!cards[0].hasPciIdentity);
        QVERIFY(!cards[1].hasPciIdentity);
    }

    // 2) 同型号 + 不同 SubSysId：可区分 → 各自分配
    {
        GpuAdapterInfo a;
        a.vendorId = 0x10DE;
        a.deviceId = 0x25A2;
        a.subSysId = 0x11111111;
        GpuAdapterInfo b = a;
        b.subSysId = 0x22222222;
        std::vector<GpuAdapterInfo> cards{a, b};
        std::vector<DisplayPciIdentity> ids{
            DisplayPciIdentity{0x10DE, 0x25A2, 0x11111111, 1, 0, 0},
            DisplayPciIdentity{0x10DE, 0x25A2, 0x22222222, 2, 0, 0}};
        pulse::platform::assignPciIdentities(cards, ids);
        QVERIFY(cards[0].hasPciIdentity);
        QVERIFY(cards[1].hasPciIdentity);
        QCOMPARE(cards[0].pciBus, 1u);
        QCOMPARE(cards[1].pciBus, 2u);
    }

    // 3) 不同型号：唯一命中
    {
        GpuAdapterInfo intel;
        intel.vendorId = 0x8086;
        intel.deviceId = 0x9A68;
        intel.subSysId = 0x50151558;
        GpuAdapterInfo nvidia;
        nvidia.vendorId = 0x10DE;
        nvidia.deviceId = 0x25A2;
        nvidia.subSysId = 0x50151558;
        std::vector<GpuAdapterInfo> cards{intel, nvidia};
        std::vector<DisplayPciIdentity> ids{
            DisplayPciIdentity{0x8086, 0x9A68, 0x50151558, 0, 2, 0},
            DisplayPciIdentity{0x10DE, 0x25A2, 0x50151558, 1, 0, 0}};
        pulse::platform::assignPciIdentities(cards, ids);
        QVERIFY(cards[0].hasPciIdentity);
        QVERIFY(cards[1].hasPciIdentity);
        QCOMPARE(cards[0].pciBus, 0u);
        QCOMPARE(cards[0].pciDevice, 2u);
    }

    // 4) SetupAPI 无对应记录：保持未知，不猜
    {
        GpuAdapterInfo card;
        card.vendorId = 0x1002;
        card.deviceId = 0x73FF;
        card.subSysId = 0x0AABBCCDD;
        std::vector<GpuAdapterInfo> cards{card};
        pulse::platform::assignPciIdentities(cards, {});
        QVERIFY(!cards[0].hasPciIdentity);
    }
}

void TestGpuEnumerator::backendReadFailureIsIsolated()
{
    struct FailingBackend final : public pulse::core::IGpuSensorBackend
    {
        bool initialize(QString *) override { return true; }
        quint32 vendorId() const override { return 0x10DE; }
        bool readSensors(const QString &, pulse::core::GpuSensorReading *) override { return false; }
        QString name() const override { return QStringLiteral("failing"); }
    };
    struct WorkingBackend final : public pulse::core::IGpuSensorBackend
    {
        bool initialize(QString *) override { return true; }
        quint32 vendorId() const override { return 0x8086; }
        bool readSensors(const QString &, pulse::core::GpuSensorReading *out) override
        {
            if (out == nullptr) {
                return false;
            }
            out->temperatureC = 42.0;
            out->detail = QStringLiteral("working");
            return true;
        }
        QString name() const override { return QStringLiteral("working"); }
    };

    std::vector<std::unique_ptr<pulse::core::IGpuSensorBackend>> backends;
    backends.push_back(std::make_unique<FailingBackend>());
    backends.push_back(std::make_unique<WorkingBackend>());

    pulse::platform::GpuProvider provider(std::move(backends));
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));

    std::vector<pulse::core::GpuInfo> gpus;
    provider.sample(gpus);
    QVERIFY(!gpus.empty());

    for (const auto &gpu : gpus) {
        // 通用数据不受任何后端影响
        QVERIFY(gpu.vramTotalBytes.value.has_value());
        QVERIFY(gpu.sharedMemoryLimitBytes.value.has_value());

        if (gpu.vendorId == 0x10DE) {
            QVERIFY2(!gpu.temperatureC.value.has_value(), "失败的后端不得产生温度");
            QCOMPARE(gpu.temperatureStatus.status, pulse::core::SensorStatus::Unavailable);
        }
        if (gpu.vendorId == 0x8086) {
            QVERIFY(gpu.temperatureC.value.has_value());
            QCOMPARE(*gpu.temperatureC.value, 42.0);
        }
    }
}

void TestGpuEnumerator::providerInitializeIsIdempotent()
{
    std::vector<std::unique_ptr<pulse::core::IGpuSensorBackend>> backends;
    backends.push_back(std::make_unique<FakeBackend>(0x10DE, 50.0));

    pulse::platform::GpuProvider provider(std::move(backends));
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));
    QVERIFY2(provider.initialize(&error), "重复初始化必须安全");

    std::vector<pulse::core::GpuInfo> first;
    provider.sample(first);
    std::vector<pulse::core::GpuInfo> second;
    provider.sample(second);

    QCOMPARE(first.size(), second.size());
    QVERIFY(!first.empty());
}


void TestGpuEnumerator::providerMapsMemoryTemperatureFromVendor()
{
    auto fake = std::make_unique<FakeBackend>(0x10DE, 60.0);
    fake->setMemoryTemperature(88.0);

    std::vector<std::unique_ptr<pulse::core::IGpuSensorBackend>> backends;
    backends.push_back(std::move(fake));

    pulse::platform::GpuProvider provider(std::move(backends));
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));

    std::vector<pulse::core::GpuInfo> gpus;
    provider.sample(gpus);
    if (gpus.empty()) {
        QSKIP("本机无 GPU 适配器");
    }

    const pulse::core::GpuInfo *nvidia = nullptr;
    for (const auto &gpu : gpus) {
        if (gpu.vendorId == 0x10DE) {
            nvidia = &gpu;
            break;
        }
    }
    if (nvidia == nullptr) {
        QSKIP("本机无 NVIDIA 适配器");
    }

    QVERIFY2(nvidia->memoryTemperatureC.value.has_value(), "Mock 成功后应写入显存温度");
    QCOMPARE(*nvidia->memoryTemperatureC.value, 88.0);
    QCOMPARE(nvidia->memoryTemperatureStatus.status, pulse::core::SensorStatus::Supported);
    QCOMPARE(*nvidia->temperatureC.value, 60.0);
}

void TestGpuEnumerator::providerRejectsInvalidMemoryTemperature()
{
    auto fake = std::make_unique<FakeBackend>(0x10DE, 60.0);
    fake->setMemoryTemperature(999.0);

    std::vector<std::unique_ptr<pulse::core::IGpuSensorBackend>> backends;
    backends.push_back(std::move(fake));

    pulse::platform::GpuProvider provider(std::move(backends));
    QString error;
    QVERIFY2(provider.initialize(&error), qPrintable(error));

    std::vector<pulse::core::GpuInfo> gpus;
    provider.sample(gpus);
    if (gpus.empty()) {
        QSKIP("本机无 GPU 适配器");
    }

    const pulse::core::GpuInfo *nvidia = nullptr;
    for (const auto &gpu : gpus) {
        if (gpu.vendorId == 0x10DE) {
            nvidia = &gpu;
            break;
        }
    }
    if (nvidia == nullptr) {
        QSKIP("本机无 NVIDIA 适配器");
    }

    QVERIFY2(!nvidia->memoryTemperatureC.value.has_value(), "无效温度必须拒绝，不得显示");
    QCOMPARE(nvidia->memoryTemperatureStatus.status, pulse::core::SensorStatus::Unavailable);
    QVERIFY(nvidia->memoryTemperatureC.detail.contains(QStringLiteral("invalid")));
    QVERIFY2(nvidia->temperatureC.value.has_value(), "其它指标不得受影响");
}
QTEST_MAIN(TestGpuEnumerator)
#include "tst_gpu_enumerator.moc"