#include "app/DemoSnapshot.h"

namespace pulse::app {

core::SystemSnapshot demoSnapshot()
{
    using pulse::core::Metric;

    core::SystemSnapshot snapshot;

    snapshot.cpu.modelName = QStringLiteral("Intel Core i7-12700H");
    snapshot.cpu.physicalCores = 12;
    snapshot.cpu.logicalCores = 20;
    snapshot.cpu.usagePercent = Metric<double>::available(38.0);
    snapshot.cpu.temperatureC = Metric<double>::available(62.0);
    snapshot.cpu.currentClockMHz = Metric<double>::available(3180.0);
    snapshot.cpu.packagePowerW = Metric<double>::unavailable(QStringLiteral("demo"));

    core::GpuInfo gpu;
    gpu.name = QStringLiteral("NVIDIA GeForce RTX 3060 Laptop");
    gpu.vendor = QStringLiteral("NVIDIA");
    gpu.isPrimary = true;
    gpu.usagePercent = Metric<double>::available(54.0);
    gpu.temperatureC = Metric<double>::available(71.0);
    gpu.vramTotalBytes = Metric<quint64>::available(6ull * 1024 * 1024 * 1024);
    gpu.vramUsedBytes = Metric<quint64>::available(3ull * 1024 * 1024 * 1024);
    snapshot.gpus.push_back(gpu);

    snapshot.memory.totalBytes = 32ull * 1024 * 1024 * 1024;
    snapshot.memory.usedBytes = Metric<quint64>::available(12698ull * 1024 * 1024);
    snapshot.memory.availableBytes = Metric<quint64>::available(19456ull * 1024 * 1024);
    snapshot.memory.usagePercent = Metric<double>::available(39.0);

    core::StorageInfo drive;
    drive.model = QStringLiteral("Samsung SSD 980 1TB");
    drive.mediaType = QStringLiteral("SSD");
    drive.isSystemDrive = true;
    drive.totalBytes = Metric<quint64>::available(931ull * 1024 * 1024 * 1024);
    drive.usedBytes = Metric<quint64>::available(412ull * 1024 * 1024 * 1024);
    drive.freeBytes = Metric<quint64>::available(519ull * 1024 * 1024 * 1024);
    drive.readBytesPerSec = Metric<double>::available(0.0);
    drive.writeBytesPerSec = Metric<double>::available(0.0);
    snapshot.drives.push_back(drive);

    core::NetworkInfo nic;
    nic.name = QStringLiteral("Ethernet");
    nic.type = QStringLiteral("Ethernet");
    nic.isUp = true;
    nic.linkSpeedBps = 1000ull * 1000 * 1000;
    nic.rxBytesPerSec = Metric<double>::available(128.4 * 1024 * 1024);
    nic.txBytesPerSec = Metric<double>::available(12.6 * 1024 * 1024);
    nic.totalRxBytes = Metric<quint64>::available(0);
    nic.totalTxBytes = Metric<quint64>::available(0);
    snapshot.network.push_back(nic);

    snapshot.power.isBatteryPresent = true;
    snapshot.power.isOnAcPower = true;
    snapshot.power.chargeState = core::ChargeState::Charging;
    snapshot.power.batteryPercent = Metric<double>::available(86.0);
    snapshot.power.batteryHealthPercent = Metric<double>::available(94.0);

    return snapshot;
}

} // namespace pulse::app

