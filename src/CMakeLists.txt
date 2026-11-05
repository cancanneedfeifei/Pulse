# Phase 1A：pulse_ui（静态库） + pulse（可执行程序）。
# pulse_core / pulse_platform / pulse_hardware 等到有真实源码的阶段再创建。

add_subdirectory(ui)

qt_add_executable(pulse main.cpp)

target_include_directories(pulse PRIVATE ${PROJECT_SOURCE_DIR}/src)

target_link_libraries(pulse
    PRIVATE
        pulse_ui
        Qt6::Widgets
        pulse_compile_options
)

set_target_properties(pulse PROPERTIES OUTPUT_NAME "Pulse")

# Debug 保留控制台便于看日志；Release 为 Windows 子系统，不弹出控制台窗口。
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    set_target_properties(pulse PROPERTIES WIN32_EXECUTABLE TRUE)
endif()
