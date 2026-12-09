# Phase 1B：pulse_ui = 主题 + 组件 + 页面 + 主窗口。

add_library(pulse_ui STATIC
    NavId.h
    theme/Theme.h
    theme/Theme.cpp
    pages/Page.h
    pages/OverviewPage.h
    pages/OverviewPage.cpp
    pages/CpuPage.h
    pages/CpuPage.cpp
    pages/GpuPage.h
    pages/GpuPage.cpp
    pages/MemoryPage.h
    pages/MemoryPage.cpp
    pages/StoragePage.h
    pages/StoragePage.cpp
    pages/NetworkPage.h
    pages/NetworkPage.cpp
    pages/PowerPage.h
    pages/PowerPage.cpp
    pages/SettingsPage.h
    pages/SettingsPage.cpp
    speedtest/SpeedTestDialog.h
    speedtest/SpeedTestDialog.cpp
    diagnosis/DiagnosisRow.h
    diagnosis/DiagnosisRow.cpp
    diagnosis/NetworkDiagnosisDialog.h
    diagnosis/NetworkDiagnosisDialog.cpp
    widgets/BarMeter.h
    widgets/BarMeter.cpp
    widgets/Spinner.h
    widgets/Spinner.cpp
    widgets/MetricTile.h
    widgets/MetricTile.cpp
    widgets/RangeSelector.h
    widgets/RangeSelector.cpp
    widgets/TaskbarMonitor.h
    widgets/TaskbarMonitor.cpp
    widgets/StatusPill.h
    widgets/StatusPill.cpp
    widgets/PageHeader.h
    widgets/PageHeader.cpp
    widgets/SectionPanel.h
    widgets/SectionPanel.cpp
    widgets/KeyValueTable.h
    widgets/KeyValueTable.cpp
    widgets/LineChart.h
    widgets/LineChart.cpp
    widgets/MetricCard.h
    widgets/MetricCard.cpp
    widgets/HardwareVisual.h
    widgets/HardwareVisual.cpp
    widgets/HardwareHero.h
    widgets/HardwareHero.cpp
    mainwindow/TopBar.h
    mainwindow/TopBar.cpp
    mainwindow/SideNav.h
    mainwindow/SideNav.cpp
    mainwindow/MainWindow.h
    mainwindow/MainWindow.cpp
    tray/TrayController.h
    tray/TrayController.cpp
)

target_include_directories(pulse_ui PUBLIC ${PROJECT_SOURCE_DIR}/src)

target_link_libraries(pulse_ui
    PUBLIC
        Qt6::Widgets
        pulse_core
    PRIVATE
        pulse_compile_options
)

