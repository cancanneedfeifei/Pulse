# Phase 1B：pulse_ui = 主题 + 组件 + 页面 + 主窗口。

add_library(pulse_ui STATIC
    theme/Theme.h
    theme/Theme.cpp
    mainwindow/MainWindow.h
    mainwindow/MainWindow.cpp
)

target_include_directories(pulse_ui PUBLIC ${PROJECT_SOURCE_DIR}/src)

target_link_libraries(pulse_ui
    PUBLIC
        Qt6::Widgets
        pulse_core
    PRIVATE
        pulse_compile_options
)
