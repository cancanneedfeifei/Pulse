cmake_minimum_required(VERSION 3.30)

project(Pulse VERSION 0.1.0 LANGUAGES CXX)

# Windows 资源（.rc：exe 图标）
enable_language(RC)

# 工具链校验：必须是 GNU（MinGW）13.x，且来自 Qt 的 mingw1310_64
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(PulseToolchainCheck)

# ---- C++20 ----
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# ---- 产物输出：全部进 <build>/bin 与 <build>/lib ----
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

# ---- Qt Widgets ----
find_package(Qt6 6.12 REQUIRED COMPONENTS Widgets Test)
qt_standard_project_setup()

# ---- 公共编译选项 ----
add_library(pulse_compile_options INTERFACE)
target_compile_options(pulse_compile_options INTERFACE
    -Wall
    -Wextra
    -Wpedantic
)
target_compile_definitions(pulse_compile_options INTERFACE
    _WIN32_WINNT=0x0A00
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    UNICODE
    _UNICODE
    QT_NO_CAST_FROM_ASCII
    QT_NO_CAST_TO_ASCII
    QT_USE_QSTRINGBUILDER
)

enable_testing()

add_subdirectory(src)
add_subdirectory(tests)
# touch
