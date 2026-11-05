# 工具链校验（AGENTS.md §2.1 / §3 / §9）
#
# 必须在 project() 之后 include，因为此时编译器信息才可用。
# 目的：从构建机制上堵死 MSVC、GCC 16.2 等错误工具链。

if(MSVC)
    message(FATAL_ERROR
        "Pulse 禁止使用 MSVC 构建。\n"
        "请使用 D:/Qt/Tools/mingw1310_64 中的 GCC 13.1.0（见 AGENTS.md §3）。")
endif()

if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    message(FATAL_ERROR
        "Pulse 只支持 MinGW-w64 GCC 13.1.0。\n"
        "当前编译器: ${CMAKE_CXX_COMPILER_ID} (${CMAKE_CXX_COMPILER})")
endif()

if(CMAKE_CXX_COMPILER_VERSION VERSION_LESS 13.0)
    message(FATAL_ERROR
        "Pulse 要求 GCC >= 13.0，当前为 ${CMAKE_CXX_COMPILER_VERSION}。")
endif()

if(NOT CMAKE_CXX_COMPILER MATCHES "mingw1310_64")
    message(WARNING
        "编译器路径不在 Qt 的 mingw1310_64 目录下：${CMAKE_CXX_COMPILER}\n"
        "请确认使用 AGENTS.md §3 规定的工具链（D:/Qt/Tools/mingw1310_64）。")
endif()

message(STATUS "Pulse toolchain: ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION} at ${CMAKE_CXX_COMPILER}")
