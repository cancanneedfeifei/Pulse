# Phase 2 起 pulse_core 具备真实实现（store / format），从 INTERFACE 升级为 STATIC。

add_library(pulse_core STATIC
    model/DataStatus.h
    model/SystemSnapshot.h
    provider/ICpuProvider.h
    provider/IMemoryProvider.h
    store/SnapshotStore.h
    store/SnapshotStore.cpp
    format/UnitFormat.h
    format/UnitFormat.cpp
    settings/AppSettings.h
    settings/AppSettings.cpp
    startup/IAutoStart.h
    startup/StartupCommand.h
    startup/StartupCommand.cpp
    analysis/UsageStatistics.h
    analysis/UsageStatistics.cpp
    alerts/TemperatureAlert.h
    alerts/TemperatureAlert.cpp
    alerts/AlertEngine.h
    alerts/AlertEngine.cpp
    speedtest/SpeedTestTypes.h
    speedtest/ThroughputMeter.h
    speedtest/ThroughputMeter.cpp
    speedtest/ISpeedTestRunner.h
    speedtest/SpeedTestController.h
    wifi/WifiSwitchController.h
    net/ProxyEndpoint.h
    net/ProxyEndpoint.cpp
    net/NetworkDiagnosis.h
    net/NetworkDiagnosis.cpp
    net/DiagnosisController.h
)

target_include_directories(pulse_core PUBLIC ${PROJECT_SOURCE_DIR}/src)

target_link_libraries(pulse_core
    PUBLIC
        Qt6::Core
    PRIVATE
        pulse_compile_options
)