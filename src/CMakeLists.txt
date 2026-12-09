# Phase 1B：core（数据模型）+ ui + 可执行程序。

add_subdirectory(core)
add_subdirectory(platform)
add_subdirectory(hardware)
add_subdirectory(ui)

qt_add_executable(pulse
    main.cpp
    ${PROJECT_SOURCE_DIR}/resources/icons/pulse.rc
    app/SamplerWorker.h
    app/SamplerWorker.cpp
    app/MonitorService.h
    app/MonitorService.cpp
    app/SpeedTestService.h
    app/SpeedTestService.cpp
    app/WifiSwitchService.h
    app/WifiSwitchService.cpp
    app/ConnectivityService.h
    app/ConnectivityService.cpp
    app/DiagnosisService.h
    app/DiagnosisService.cpp
)

target_include_directories(pulse PRIVATE ${PROJECT_SOURCE_DIR}/src)

target_link_libraries(pulse
    PRIVATE
        pulse_ui
        pulse_platform
        pulse_hardware
        Qt6::Widgets
        pulse_compile_options
)

qt_add_resources(pulse "pulse_assets"
    PREFIX "/"
    BASE "${PROJECT_SOURCE_DIR}/resources"
    FILES
        "${PROJECT_SOURCE_DIR}/resources/qss/pulse.qss"
        "${PROJECT_SOURCE_DIR}/resources/icons/pulse-16.png"
        "${PROJECT_SOURCE_DIR}/resources/icons/pulse-20.png"
        "${PROJECT_SOURCE_DIR}/resources/icons/pulse-24.png"
        "${PROJECT_SOURCE_DIR}/resources/icons/pulse-32.png"
        "${PROJECT_SOURCE_DIR}/resources/icons/pulse-40.png"
        "${PROJECT_SOURCE_DIR}/resources/icons/pulse-48.png"
        "${PROJECT_SOURCE_DIR}/resources/icons/pulse-64.png"
        "${PROJECT_SOURCE_DIR}/resources/icons/pulse-128.png"
        "${PROJECT_SOURCE_DIR}/resources/icons/pulse-256.png"
        "${PROJECT_SOURCE_DIR}/resources/icons/check.svg"
)

set_target_properties(pulse PROPERTIES OUTPUT_NAME "Pulse")

if(CMAKE_BUILD_TYPE STREQUAL "Release")
    set_target_properties(pulse PROPERTIES WIN32_EXECUTABLE TRUE)
endif()
