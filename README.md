# Pulse

**Windows 桌面硬件实时监控软件** — 深色、克制、只读观测。

一眼看清 CPU / GPU / 内存 / 硬盘 / 网络 / 电源的实时状态；每个硬件都有独立详情页。能读到就给真实数字，读不到就明确显示 `N/A`。

---

## 当前状态

> **Phase 2 已完成（待用户验收）：Overview / CPU / MEMORY 接入真实数据（1 s 采样、300 点历史、五态），其余硬件保持 `N/A`。**

| 阶段 | 主题 | 状态 |
|---|---|---|
| Phase 0 | 项目初始化：规范、架构、需求、路线 | ✅ 已完成 |
| Phase 1A | Foundation：构建骨架 + 最小主窗口 | ✅ 已完成（待验收） |
| Phase 1B | UI：Sidebar / TopBar / Overview / 详情页 / 图表 | ✅ 已完成（待验收） |
| Phase 2 | CPU & Memory Monitoring | ⬜ |
| Phase 3 | GPU Monitoring | ⬜ |
| Phase 4 | Storage & Network Monitoring | ⬜ |
| Phase 5 | Power Monitoring | ⬜ |

### 已实现功能

- CMake 工程（MinGW-w64 GCC 13.1.0 + Ninja 1.12.1 + Qt 6.12.0 Widgets），`mingw-debug` / `mingw-release` 双预设。
- 主窗口 `pulse::ui::MainWindow`：标题 `Pulse`，默认 1280×720（最小 1024×640），顶部栏 + 左侧导航 + 页面栈，页面超高时滚动而非裁切。
- 可正常启动与关闭；Debug 为控制台子系统，Release 为 GUI 子系统（不弹控制台）。
- 构建期工具链校验：拒绝 MSVC 与非 GCC 13.x。
- 8 个页面：Overview 仪表盘 + CPU / GPU / MEMORY / STORAGE / NETWORK / POWER 详情页 + Settings。
- Overview 为 **3 列 × 2 行、六张等宽等高卡片**，整页高度均分，点击卡片跳转详情页。
- 组件库：`MetricCard` / `MetricTile` / `BarMeter` / `LineChart`（Axis + Spark 双模式）/ `StatusPill` / `PageHeader` / `SectionPanel` / `KeyValueTable`。
- 深色主题：7 个颜色 token 驱动的单一 QSS（无内联样式、无渐变、无动画），数字使用等宽字体。
- 真实数据链路：MonitorService（专用采样线程）+ SnapshotStore（300 点环形缓存）+ CPU（PDH % Processor Utility / % Processor Performance）与 Memory（GlobalMemoryStatusEx）两个 provider。
- 12 个 Qt Test 测试套件（含 provider 契约测试与采样线程测试），ctest 全绿。

**全部六个模块均已实现**：CPU / 内存 / GPU / 存储 / 网络 / 电源。CPU 核心温度无可靠通用来源（需内核驱动），按规则保持 `N/A`；CPU 页面显示的是 ACPI 热区温度（已标注来源）。电池健康度通过 Battery Class Driver IOCTL 读取。

### 后续计划（按阶段交付）

| 阶段 | 功能 |
|---|---|
| Phase 2 | CPU 使用率 / 型号 / 核心数 / 线程数 / 频率；内存总量 / 已用 / 可用 / 使用率；真实数据接入 Overview 与详情页 |
| Phase 3 | GPU 型号 / 使用率 / 温度 / 显存 / 频率 / 功耗 / 风扇（支持时） |
| Phase 4 | 硬盘型号 / 类型 / 容量 / 读写速度 / 温度 / SMART；网络上下行速率 / 累计流量 / 连接状态 |
| Phase 5 | 电池电量 / 充电状态 / 外接电源 / 功率 / 健康度（支持时） |

---

## 页面结构

```text
顶部状态栏：PULSE · 机器名/系统版本 · DEMO 徽标 · 时间
┌────────────┬──────────────────────────────────────────┐
│ OVERVIEW   │  Overview 全局仪表盘：3 列 × 2 行等宽卡片   │
│ CPU        │   ┌───────┬───────┬───────┐               │
│ GPU        │   │  CPU  │  GPU  │ MEMORY│               │
│ MEMORY     │   ├───────┼───────┼───────┤               │
│ STORAGE    │   │NETWORK│STORAGE│ POWER │               │
│ NETWORK    │   └───────┴───────┴───────┘               │
│ POWER      │   点击任意卡片 → 跳转对应详情页              │
│ SETTINGS   │   每个详情页：4 指标 + 历史曲线 + 明细       │
└────────────┴──────────────────────────────────────────┘
```

---

## 技术栈

| 项 | 选型 |
|---|---|
| 语言 | C++20 |
| 框架 | Qt 6.12.0（Qt Widgets） |
| 样式 / 绘图 | QSS + QPainter |
| 构建 | CMake 3.30.5 + Ninja 1.12.1 |
| 编译器 | MinGW-w64 GCC 13.1.0 |
| IDE | VS Code |
| 平台 | Windows 10 / 11 x64 |

不使用 MSVC、QML、Qt Charts、数据库或任何 Web 前端技术。

---

## 环境要求

| 组件 | 路径 | 版本 |
|---|---|---|
| Qt | `D:/Qt/6.12.0/mingw_64` | 6.12.0 |
| MinGW | `D:/Qt/Tools/mingw1310_64` | 13.1.0 |
| CMake | `D:/Qt/Tools/CMake_64/bin/cmake.exe` | 3.30.5 |
| Ninja | `D:/Qt/Tools/Ninja/ninja.exe` | 1.12.1 |

**PATH 必须包含**（否则编译会静默失败）：

```powershell
$env:PATH = 'D:\Qt\Tools\mingw1310_64\bin;D:\Qt\6.12.0\mingw_64\bin;' + $env:PATH
```

---

## 构建与运行

```powershell
$env:PATH = 'D:\Qt\Tools\mingw1310_64\bin;D:\Qt\6.12.0\mingw_64\bin;' + $env:PATH
$cmake = 'D:\Qt\Tools\CMake_64\bin\cmake.exe'

& $cmake --preset mingw-debug          # 配置
& $cmake --build --preset mingw-debug  # 构建
& $cmake --build --preset mingw-release
D:\PulseBuild\mingw-debug\bin\Pulse.exe   # 运行
```

> **构建输出在 `D:/PulseBuild/<preset>/`，不在仓库内。**
> 源码路径含中文（`D:\Agent项目开发\Pulse`），Qt 的 `moc` 无法向非 ASCII 路径写文件，详见 [docs/DEVELOPMENT.md §9.3](docs/DEVELOPMENT.md)。

详细步骤、VS Code 配置、排错见 [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md)。

---

## 目录结构

```text
Pulse/
├── WORKFLOW_RULES.md      # Agent 授权级别与停止机制（每次任务前必读）
├── AGENTS.md              # 技术开发协议（技术栈、架构、命名、DoD）
├── README.md
├── CMakeLists.txt         # 顶层构建入口（C++20 / Qt6 Widgets / 工具链校验）
├── CMakePresets.json      # mingw-debug / mingw-release
├── cmake/
│   └── PulseToolchainCheck.cmake   # 拒绝 MSVC / 非 GCC 13.x
├── docs/
│   ├── PROJECT.md         # 产品定位、页面信息架构、功能范围
│   ├── REQUIREMENTS.md    # 可验收的需求条目（FR / DA / UI / NF）
│   ├── ARCHITECTURE.md    # 分层、数据模型、数据流、线程模型
│   └── DEVELOPMENT.md     # Phase 路线、阶段门禁、构建、测试、排错
├── src/
│   ├── main.cpp           # 创建 MainWindow 并进入事件循环
│   ├── ui/
│   │   ├── CMakeLists.txt
│   │   └── mainwindow/    # MainWindow.h / MainWindow.cpp（Phase 1A 最小窗口）
│   ├── app/               # 进程入口与装配（Phase 1B 起）
│   ├── core/              # 数据模型、采样调度、缓存（Phase 2 起）
│   ├── platform/          # Windows 原生 API 适配（Phase 2 起）
│   └── hardware/          # 厂商传感器适配（Phase 3 起）
├── resources/             # QSS、图标、字体（Phase 1B 起）
└── tests/                 # Qt Test 单元测试
```

构建输出：`D:/PulseBuild/<preset>/`（仓库外，不进版本库）。

---

## 设计要点

- **统一数据模型**：`SystemSnapshot` 是唯一数据源，Overview 与详情页读同一份快照，不重复采集。
- **线程隔离**：采集在独立线程，跨线程只传不可变快照，UI 线程不做硬件 I/O。
- **诚实优先**：五项数据状态（`Loading` / `Available` / `Unavailable` / `Error` / `Stale`），不可用一律 `N/A`，绝不填充 0 或假数据。
- **原生优先**：PDH / DXGI / IP Helper 等 Windows API；厂商 SDK 运行时动态加载，缺失即降级。
- **只读**：不改系统设置、不装驱动、不联网、不上报。

---

## 文档

| 文档 | 内容 |
|---|---|
| [WORKFLOW_RULES.md](WORKFLOW_RULES.md) | Agent 授权级别（L0–L3）、强制停止机制、代码修改边界、歧义处理 |
| [AGENTS.md](AGENTS.md) | 技术栈锁定、禁止事项、架构与线程规则、命名规范、完成定义 |
| [docs/PROJECT.md](docs/PROJECT.md) | 产品定位、目标用户、页面信息架构、功能范围、暂不开发项 |
| [docs/REQUIREMENTS.md](docs/REQUIREMENTS.md) | 功能 / 数据可用性 / UI / 非功能需求与验收口径 |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | 系统架构、模块职责、数据模型、数据流、线程模型 |
| [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md) | Phase 1–5 路线与验收、环境、构建、测试、排错 |
| [docs/UI_DESIGN.md](docs/UI_DESIGN.md) | 界面布局、设计 token、组件规范（Phase 1B 冻结版） |
| [docs/PLAN_1B.md](docs/PLAN_1B.md) | Phase 1B 实施计划与任务分解 |

---

## 许可

待定（TBD）。
