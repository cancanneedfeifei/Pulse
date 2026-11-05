# Phase 1A：pulse_ui 只包含最小主窗口。

add_library(pulse_ui STATIC
    mainwindow/MainWindow.h
    mainwindow/MainWindow.cpp
)

target_include_directories(pulse_ui PUBLIC ${PROJECT_SOURCE_DIR}/src)

target_link_libraries(pulse_ui
    PUBLIC
        Qt6::Widgets
    PRIVATE
        pulse_compile_options
)
