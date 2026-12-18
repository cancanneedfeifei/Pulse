# Phase 2：Windows 原生采集层。对外只暴露 core 的类型，不暴露 Win32。

add_library(pulse_platform STATIC
    win/PdhQuery.h
    win/PdhQuery.cpp
    win/CpuProvider.h
    win/CpuProvider.cpp
    win/MemoryProvider.h
    win/MemoryProvider.cpp
    win/GpuEnumerator.h
    win/GpuEnumerator.cpp
    win/GpuEngineAggregator.h
    win/GpuEngineAggregator.cpp
    win/GpuPdhSource.h
    win/GpuPdhSource.cpp
    win/GpuProvider.h
    win/GpuProvider.cpp
    win/StorageParsing.h
    win/StorageParsing.cpp
    win/StorageProvider.h
    win/StorageProvider.cpp
    win/NetworkAccumulator.h
    win/NetworkAccumulator.cpp
    win/NetworkProvider.h
    win/NetworkProvider.cpp
    win/BatteryParsing.h
    win/BatteryParsing.cpp
    win/PowerProvider.h
    win/PowerProvider.cpp
    win/SpeedTestRunner.h
    win/SpeedTestRunner.cpp
    win/WifiLink.h
    win/WifiLink.cpp
    win/WifiSwitcher.h
    win/WifiSwitcher.cpp
    win/NetworkDiagnostics.h
    win/NetworkDiagnostics.cpp
    win/DiagnosisProbe.h
    win/DiagnosisProbe.cpp
    win/AutoStart.h
    win/AutoStart.cpp
)

target_include_directories(pulse_platform PUBLIC ${PROJECT_SOURCE_DIR}/src)

target_link_libraries(pulse_platform
    PUBLIC
        pulse_core
        Qt6::Core
    PRIVATE
        pulse_compile_options
        pdh
        advapi32
        iphlpapi
        setupapi
        dxgi
        winhttp
        wlanapi
        ws2_32
)