# Pulse

**Windows 桌面硬件实时监控工具** — C++20 + Qt 6 Widgets，深色、克制、只读观测。

一眼看清 CPU / GPU / 显存 / 内存 / 磁盘 / 网络 / 电源的实时状态；每个模块都有独立详情页。
能读到就给真实数字，读不到就明确显示 `N/A` 并说明原因——**不填 0、不估算、不联网上报**。

> **下载**：[Pulse 0.1.0 · Windows x64](https://github.com/cancanneedfeifei/Pulse/releases/latest) — 解压即用，无需安装

![Pulse 总览](docs/screenshots/overview.png)

---

## 功能

| 模块 | 监控内容 |
|---|---|
| **CPU** | 使用率、型号、物理/逻辑核心数、当前频率、ACPI 热区温度、封装功耗、每核心使用率 |
| **GPU** | 多卡识别与切换、使用率、核心温度、显存（已用/总量/剩余/占用率）、核心与显存频率、功耗、风扇、显存温度（NVML 支持时） |
| **内存** | 总量、已用、可用、使用率、已提交内存、缓存 |
| **存储** | 每块物理盘（型号/总线/介质/容量/温度/健康度）、读写速率、**按盘切换查看**、卷列表与归属 |
| **网络** | 上下行速率、累计流量、链路速率、Wi-Fi 频段/信道/协议/协商速率/信号、**网络测速（直连，不受系统代理影响）**、**Wi-Fi 频段诊断与一键切 5 GHz**、**连接状态诊断（系统代理是否可用 / 默认网关）**、**一键网络诊断（网络连接 / WLAN 质量 / 网络协议 / DNS / 后台下载 / 应用联网）** |
| **电源** | 电量、充电状态、AC 供电、功率、剩余时间、设计/满充容量、循环次数、健康度 |
| **外壳** | 托盘、任务栏监控条、多类提醒（温度 / 网络不可用 / Wi-Fi 频段 2.4 GHz / 磁盘剩余 / CPU 持续高负载）、**开机自启（登录后静默到托盘）**、**窗口大小与位置记忆**、**1/3/5 分钟历史曲线（支持悬停读数）**、**总览卡片 5 分钟均值参照**、**测速最近 5 次记录** |

---

## 设计原则

- **诚实优先**：每个指标是 `Metric<T>`（值 + 状态 + 原因），五态：`Loading / Available / Unavailable / Error / Stale`。非 `Available` 一律 `N/A`，悬停可见原因；曲线遇到空值断线，不插值。
- **只读观测**：除用户在设置中主动开启的开机自启（写当前用户启动项）外，不改系统设置、不装驱动、不写用户目录、无遥测、无自动更新；只有用户主动触发的测速才出网。
- **轻量**：单进程、默认 1 Hz 采样、300 点环形历史（≈5 分钟）、UI 线程不做超过 5 ms 的操作、只有当前可见页参与刷新；阻塞操作（测速、切频）与连接探测各自独立线程。
- **分层**：`core` 定接口与数据模型，`platform` / `hardware` 实现，`app` 装配，`ui` 只画界面；`pulse_ui` 不依赖 `platform` / `hardware`。

---

## 技术栈

| 项 | 选型 |
|---|---|
| 语言 | C++20 |
| 框架 | Qt 6.12.0（Widgets，无 QML） |
| 样式 / 绘图 | QSS（集中管理）+ QPainter 自绘图表 |
| 构建 | CMake 3.30.5 + Ninja 1.12.1 |
| 编译器 | MinGW-w64 GCC 13.1.0 |
| 平台 | Windows 10 / 11 x64 |
| 数据源 | PDH、DXGI、NVML（动态加载）、SetupAPI + IOCTL、WLAN API、WinHTTP、IP Helper |

不使用 MSVC、QML、Qt Charts、数据库或任何 Web 前端。

---

## 构建与运行

```powershell
# 依赖：Qt 6.12.0 (mingw_64)、MinGW GCC 13.1.0、CMake ≥ 3.30、Ninja
$env:PATH = 'D:\Qt\Tools\mingw1310_64\bin;D:\Qt\6.12.0\mingw_64\bin;' + $env:PATH
$cmake = 'D:\Qt\Tools\CMake_64\bin\cmake.exe'

& $cmake --preset mingw-debug          # 配置
& $cmake --build --preset mingw-debug  # 构建
& $cmake --build --preset mingw-release
D:\PulseBuild\mingw-debug\bin\Pulse.exe   # 运行
```

- 构建产物输出到 `D:/PulseBuild/<preset>/`，**不在仓库内**。
- 源码路径含中文时 Qt 的 `moc` 无法写入，构建目录必须是纯 ASCII 路径（详见 [docs/DEVELOPMENT.md §9.3](docs/DEVELOPMENT.md)）。
- 运行 `ctest --preset mingw-debug` 执行测试（当前 24 个套件，全部通过）。

---

## 项目结构

```text
Pulse/
├── CMakeLists.txt / CMakePresets.json   # 构建入口与双预设
├── cmake/                               # 工具链校验（拒绝 MSVC / 非 GCC 13）
├── docs/                                # 架构、需求、设计、各功能计划
├── resources/                           # QSS、图标
├── src/
│   ├── app/         # 装配、采样线程、各服务（测速、切频）
│   ├── core/        # 数据模型、历史缓存、格式化、规则与接口
│   ├── platform/    # Win32 适配（PDH / IP Helper / WLAN / WinHTTP / IOCTL）
│   ├── hardware/    # 厂商传感器（NVML，动态加载）
│   └── ui/          # 主窗口、8 个页面、组件、主题
└── tests/           # Qt Test 单元与页面测试
```

---

## 路线图

**Pulse INSIGHT（规划中）**：为网络增加链路质量采集与基础诊断——
网关 1 Hz / 外网 5 s 的 ICMP 探测，30 s / 60 s 窗口统计 RTT、丢包、抖动，并在
「2.4 GHz + 网关丢包 > 1% 持续 30 秒」时给出带证据的诊断。

后续：WLAN 断连/漫游事件、频段时间线、历史容量与持久化（默认仍不落盘）。

---

## 文档

| 文档 | 内容 |
|---|---|
| [docs/PROJECT.md](docs/PROJECT.md) | 产品定位、信息架构、功能范围 |
| [docs/REQUIREMENTS.md](docs/REQUIREMENTS.md) | 可验收的需求条目（FR / DA / UI / NF） |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | 分层、数据模型、数据流、线程模型、平台适配 |
| [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md) | 环境、构建、测试、排错、阶段路线 |
| [docs/UI_DESIGN.md](docs/UI_DESIGN.md) | 界面布局、设计 token、组件规范 |
| [AGENTS.md](AGENTS.md) | 技术栈约束、架构/线程规则、命名规范、完成定义 |

---

## 许可

暂未指定（代码公开，欢迎阅读与交流）。
