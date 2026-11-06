#include <QtTest>

#include "core/provider/IGpuProvider.h"
#include "hardware/NvmlBackend.h"
#include "platform/win/GpuEnumerator.h"

class TestNvmlBackend : public QObject
{
    Q_OBJECT

private slots:
    void reportsAvailabilityHonestly();
    void readsSensorsForNvidiaAdapter();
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

QTEST_MAIN(TestNvmlBackend)
#include "tst_nvml_backend.moc"