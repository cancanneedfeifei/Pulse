# 每个测试一个可执行文件；资源随测试目标一起编译，避免静态库资源被裁剪。

function(pulse_add_test name)
    qt_add_executable(${name} ${name}.cpp)
    target_link_libraries(${name}
        PRIVATE
            pulse_ui
            pulse_core
            Qt6::Widgets
            Qt6::Test
            pulse_compile_options
    )
    qt_add_resources(${name} "${name}_assets"
        PREFIX "/"
        BASE "${PROJECT_SOURCE_DIR}/resources"
        FILES "${PROJECT_SOURCE_DIR}/resources/qss/pulse.qss"
    )
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endfunction()

pulse_add_test(tst_theme)
pulse_add_test(tst_shell)
pulse_add_test(tst_widgets)
pulse_add_test(tst_linechart)
pulse_add_test(tst_overview)
pulse_add_test(tst_pages)
pulse_add_test(tst_settings)
pulse_add_test(tst_alerts)
pulse_add_test(tst_store)
pulse_add_test(tst_history)
pulse_add_test(tst_proxy_endpoint)
pulse_add_test(tst_format)
pulse_add_test(tst_cpu_provider)
target_link_libraries(tst_cpu_provider PRIVATE pulse_platform)
pulse_add_test(tst_memory_provider)
pulse_add_test(tst_gpu_enumerator)
pulse_add_test(tst_gpu_aggregator)
pulse_add_test(tst_gpu_pdh_source)
pulse_add_test(tst_nvml_backend)
pulse_add_test(tst_storage_parsing)
target_link_libraries(tst_storage_parsing PRIVATE pulse_platform)
pulse_add_test(tst_storage_provider)
target_link_libraries(tst_storage_provider PRIVATE pulse_platform)
pulse_add_test(tst_network_accumulator)
target_link_libraries(tst_network_accumulator PRIVATE pulse_platform)
pulse_add_test(tst_battery_parsing)
target_link_libraries(tst_battery_parsing PRIVATE pulse_platform)
pulse_add_test(tst_power_provider)
target_link_libraries(tst_power_provider PRIVATE pulse_platform)
target_link_libraries(tst_nvml_backend PRIVATE pulse_platform pulse_hardware)
target_link_libraries(tst_gpu_pdh_source PRIVATE pulse_platform)
target_link_libraries(tst_gpu_aggregator PRIVATE pulse_platform)
target_link_libraries(tst_gpu_enumerator PRIVATE pulse_platform)
target_link_libraries(tst_memory_provider PRIVATE pulse_platform)
pulse_add_test(tst_monitor_service)
target_sources(tst_monitor_service PRIVATE
    ${PROJECT_SOURCE_DIR}/src/app/MonitorService.cpp
    ${PROJECT_SOURCE_DIR}/src/app/SamplerWorker.cpp
)
pulse_add_test(tst_speedtest)
pulse_add_test(tst_diagnosis)
pulse_add_test(tst_diagnosis_probe)
target_link_libraries(tst_diagnosis_probe PRIVATE pulse_platform)
pulse_add_test(tst_alert_engine)
pulse_add_test(tst_usage_statistics)
pulse_add_test(tst_startup_command)
pulse_add_test(tst_autostart)
target_link_libraries(tst_autostart PRIVATE pulse_platform)





