# Phase 3：厂商传感器后端。只通过 LoadLibraryW 动态加载厂商 DLL。

add_library(pulse_hardware STATIC
    NvmlBackend.h
    NvmlBackend.cpp
)

target_include_directories(pulse_hardware PUBLIC ${PROJECT_SOURCE_DIR}/src)

target_link_libraries(pulse_hardware
    PUBLIC
        pulse_core
        Qt6::Core
    PRIVATE
        pulse_compile_options
)