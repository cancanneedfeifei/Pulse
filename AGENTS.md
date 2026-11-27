# AGENTS.md — Pulse 项目开发规则

> 本文件是 Pulse 项目的**技术开发约定**（编码、架构、线程、UI、构建、验收）。
> **每次任务开始前必须先读 [WORKFLOW_RULES.md](WORKFLOW_RULES.md)**——它规定授权级别与停止机制，优先级高于本文件中的流程性描述。
> 规则冲突时，优先级：**用户明确指令 > WORKFLOW_RULES.md（授权与停止） > 本文件 > 其他文档**。
> 文档地图与分工见文末 [附录 A](#附录-a文档地图)。

---

## 0. 强制前置：工作流程与授权

每次任务开始前必须阅读 [WORKFLOW_RULES.md](WORKFLOW_RULES.md)，并遵守其全部规则。要点：

- **规划 ≠ 执行授权**：拆分阶段、制定计划、分析架构、写文档，都不产生代码开发授权。
- **阶段拆分 ≠ 阶段启动**：新增或拆分 Phase / 子阶段只产出计划表，状态仍为"未开始"。
- **未经用户明确授权**，不得创建或修改代码与构建文件，不得构建或运行，不得开始下一阶段。
- 执行（L2）与验收 / 阶段切换（L3）必须获得用户明确授权；级别判定见 WORKFLOW_RULES §1。
- 无法判断是否已授权时，按 WORKFLOW_RULES §7 先询问，不得自行推断。
- **推送（`git push`）不属于执行授权**：平时只做本地提交；**整个 Plan 阶段完成后**汇总一次，经用户同意再推送（WORKFLOW_RULES §5.1）。

---

## 1. 项目速览

| 项 | 内容 |
|---|---|
| 名称 | Pulse |
| 定位 | Windows 桌面硬件实时监控软件（深色、克制的电竞科技风） |
| 平台 | Windows 10 / Windows 11，x86_64 |
| 语言 | C++20 |
| 框架 | Qt 6.12.0（Qt Widgets + QSS + QPainter） |
| 构建 | CMake 3.30.5 + Ninja 1.12.1 |
| 编译器 | MinGW-w64 GCC 13.1.0 |
| 当前阶段 | **Phase 5（Power）已关闭**：Phase 1A–5 全部完成并验收 |

产品范围与阶段计划见 [docs/PROJECT.md](docs/PROJECT.md)，架构细节见 [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)，环境与构建细节见 [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md)。

---

## 2. 技术栈锁定（未经用户明确同意不得更改）

| 技术 | 选型 | 锁定 |
|---|---|---|
| 语言标准 | C++20 | ✅ |
| 桌面框架 | Qt 6.12.0 | ✅ |
| UI 技术 | Qt Widgets | ✅ |
| 样式 | QSS（集中管理） | ✅ |
| 自定义绘制 | QPainter | ✅ |
| 构建系统 | CMake（≥3.30，presets） | ✅ |
| 生成器 | Ninja | ✅ |
| 编译器 | MinGW-w64 GCC 13.1.0（x86_64-posix-seh） | ✅ |
| IDE | VS Code | ✅ |
| 目标系统 | Windows 10 / 11 x64 | ✅ |

### 2.1 绝对禁止

- ❌ 使用 MSVC 编译器或 Visual Studio 作为必要开发环境。
- ❌ 使用 Qt Quick / QML / Qt Quick Controls / `.qml` 文件。
- ❌ 使用 Qt Charts、QtGraphs、Qt Data Visualization 做图表（图表必须用 QPainter 自绘）。
- ❌ 引入 C# / .NET / WPF / WinUI / Electron / React / Vue 或任何替代 GUI 框架。
- ❌ 使用 GCC 16.2.0（或任何非 `D:/Qt/Tools/mingw1310_64` 的 GCC）编译本项目。
- ❌ 更换 Qt 版本、CMake、Ninja 或上述任何路径。
- ❌ 引入数据库（SQLite 等）、本地 HTTP 服务、遥测/上报、自动更新。
- ❌ 引入未经用户批准的第三方库（含 header-only）。
- ❌ 在 `pulse_core` 中直接 `#include <windows.h>` 或调用 Win32 API。
- ❌ 在 UI 线程执行阻塞式硬件查询（WMI、IOCTL、`LoadLibrary` 探测等）。
- ❌ 用 `0` / `-1` / 随机值 / 上次值填充不可用的传感器数据。
- ❌ 未经确认擅自改变产品方向、页面结构或视觉基调。

---

## 3. 工具链路径（实测有效，硬编码于 `CMakePresets.json`）

| 组件 | 路径 | 实测版本 |
|---|---|---|
| Qt | `D:/Qt/6.12.0/mingw_64` | 6.12.0 |
| MinGW | `D:/Qt/Tools/mingw1310_64` | GCC/G++ 13.1.0 (x86_64-posix-seh-rev1) |
| CMake | `D:/Qt/Tools/CMake_64/bin/cmake.exe` | 3.30.5 |
| Ninja | `D:/Qt/Tools/Ninja/ninja.exe` | 1.12.1 |
| windeployqt | `D:/Qt/6.12.0/mingw_64/bin/windeployqt.exe` | 6.12.0 |

- 所有命令**显式使用绝对路径**，不依赖 `PATH` 中可能存在的其他 GCC / CMake / Ninja。
- 若机器上存在其他 MinGW（例如 GCC 16.2.0），**永远不要**把它加入 `PATH` 或让 CMake 自动探测到它。
- 路径发生变化时，只允许修改 `CMakePresets.json` 与本表，不得散落到其他文件。
- **不要重复安装、修改或"修复"已经配置好的开发环境**（Qt / MinGW / CMake / Ninja 均已验证可用）。

### 3.1 非 ASCII 路径限制（已知问题，Phase 1A 落地时必须处理）

源码目录 `D:\Agent项目开发\Pulse` 含中文。实测：Qt 的 `moc.exe` **无法向含非 ASCII 字符的路径创建文件**
（`moc: Cannot create ...`）；同一份源码输出到 ASCII 路径则成功。

- 读取中文路径源码、`g++` 编译、`ninja` 调度均正常；失败只发生在 Qt 工具**写**中文路径时。
- 因此构建目录必须位于纯 ASCII 路径（或在 ASCII 路径下打开工程）。
- **构建目录已定**：`D:/PulseBuild/<preset>`（仓库外 ASCII 路径），已写入 `CMakePresets.json` 的 `binaryDir`；决策记录见 [docs/DEVELOPMENT.md §9.3](docs/DEVELOPMENT.md)。不得由 Agent 擅自变更。

---

## 4. 架构规则

### 4.1 目录结构（目标形态）

```text
Pulse/
├── WORKFLOW_RULES.md          # 授权级别与停止机制（每次任务前必读）
├── AGENTS.md                  # 本文件：技术开发规则
├── README.md                  # 快速开始
├── CMakeLists.txt             # 顶层构建入口（Phase 1 创建）
├── CMakePresets.json          # 构建预设（Phase 1 创建）
├── cmake/                     # 构建辅助模块（工具链校验等）
├── docs/                      # 项目文档
│   ├── PROJECT.md
│   ├── REQUIREMENTS.md
│   ├── ARCHITECTURE.md
│   └── DEVELOPMENT.md
├── resources/                 # qss/、icons/、fonts/（Qt 资源，非源码）
├── src/
│   ├── app/                   # 进程入口与装配（composition root）
│   ├── core/                  # 数据模型、采样调度、历史缓存（纯逻辑）
│   ├── platform/              # Windows 原生 API 适配
│   ├── hardware/              # 厂商专有传感器适配（NVML / ADLX / IGCL）
│   └── ui/                    # 窗口、页面、组件、主题
└── tests/                     # 单元测试（Qt Test）
```

### 4.2 构建目标与依赖方向

CMake 目标：`pulse_core`、`pulse_platform`、`pulse_hardware`、`pulse_ui`（均 STATIC）+ 可执行目标 `pulse`（产物 `Pulse.exe`）。

> **Phase 1A 只创建 `pulse_ui` 与 `pulse`**。`pulse_core` / `pulse_platform` / `pulse_hardware` 在具备真实源码时再创建——不建立空目标、不铺空文件（§11）。
> 现状：`pulse_core`（Phase 2 起，STATIC）、`pulse_platform`（Phase 2 起）、`pulse_hardware`（Phase 3 起，NVML）均已创建并验收通过构建。

```text
                 ┌──────────────┐
                 │     app      │  ← 唯一允许同时依赖所有层的地方
                 └──┬───┬───┬───┘
          ┌─────────┘   │   └─────────┐
          ▼             ▼             ▼
   ┌────────────┐ ┌────────────┐ ┌────────────┐
   │ pulse_ui   │ │pulse_platf.│ │pulse_hardw.│
   └─────┬──────┘ └─────┬──────┘ └─────┬──────┘
         │              │              │
         └──────────────┴──────┬───────┘
                               ▼
                        ┌────────────┐
                        │ pulse_core │  ← 不依赖任何上层；只依赖 Qt6::Core
                        └────────────┘
```

**依赖铁律**

1. `pulse_core` 只链接 `Qt6::Core`，不得链接 Widgets/Gui，不得包含任何平台头文件。
2. `pulse_ui` 只链接 `pulse_core`（+ `Qt6::Widgets`/`Qt6::Gui`），**不得**链接 `pulse_platform` / `pulse_hardware`，**不得**直接 include 这两层的头文件。
3. `pulse_platform` / `pulse_hardware` 链接 `pulse_core`，实现 core 中声明的接口；其公开头文件不得暴露 Win32 或厂商 SDK 类型。
4. `pulse_hardware` 只能通过 `LoadLibraryW` + `GetProcAddress` 动态加载厂商 DLL（NVML/ADLX 等），**禁止**链接期依赖、禁止随包分发厂商 DLL。
5. 依赖倒置：接口（`I*Provider`）声明在 `core`，实现在 `platform`/`hardware`，装配在 `app`。**禁止**使用服务定位器或全局单例注册表。
6. 不做虚假的跨平台抽象：本项目只支持 Windows，不要为"将来可能移植"引入无用的 `#ifdef` 分支或多层抽象。隔离平台代码的目的是可测试与可替换，不是移植。

### 4.3 职责边界

| 模块 | 负责 | 明确不负责 |
|---|---|---|
| `app` | 进程启动、QApplication 初始化、装配 provider/service/窗口、异常兜底 | 业务逻辑、硬件访问细节 |
| `core` | 统一数据模型（`SystemSnapshot`）、采样调度、数据缓存与历史环形缓冲、单位格式化、数据状态判定 | Win32 调用、UI、厂商 SDK |
| `platform` | Win32 API 封装（PDH、`GetSystemTimes`、`GlobalMemoryStatusEx`、IP Helper、`GetSystemPowerStatus` 等） | 聚合、呈现、绘制 |
| `hardware` | 厂商传感器探测与读取（GPU 温度/功耗/显存、主板传感器） | 通用指标兜底（那属于 platform） |
| `ui` | 主窗口、侧边导航、8 个页面（Overview + 6 详情 + Settings）、卡片/图表组件、主题与 QSS | 直接读硬件、起线程采集、写文件 |

---

## 5. 线程规则

1. **UI 线程只做 UI。** 任何预期耗时 > 5 ms 的操作不得在 UI 线程执行。
2. **采集在独立线程**，UI 与采集之间只通过 `Qt::QueuedConnection` 的信号槽传递**不可变值类型** `SystemSnapshot`；禁止共享可变状态、禁止用互斥锁保护采集数据。
3. 每个 `QObject` 的线程亲和性固定：在哪个线程创建就只在该线程调用；跨线程只走信号槽。`QTimer` 必须在它所属线程中创建和启动。
4. 停止线程用「请求停止 + `quit()` + `wait(超时)`」；**禁止** `QThread::terminate()`、禁止 `detach` 后任其运行、禁止在析构中无限期 `wait()` 无超时阻塞关闭流程。
5. 慢速采集（WMI、SMART/IOCTL、厂商 SDK 首次探测）必须放在**独立的慢速采集通道**，不得拖慢快速通道。判定阈值：单个 provider 最坏耗时 > 50 ms 即视为慢速。
6. 线程数量上限：Phase 1 **没有**采集线程；Phase 2–5 为 1 个采样线程（+ Qt 事件循环线程）；引入慢速通道后为 2 个。超过 3 个必须先在文档中说明理由。

---

## 6. 统一数据模型与数据真实性（不可妥协）

1. **统一数据模型**：`SystemSnapshot` 是一次系统状态快照，包含 `CpuInfo` / `GpuInfo` / `MemoryInfo` / `PhysicalDiskInfo` + `VolumeInfo`（物理盘与逻辑卷分开）/ `NetworkInfo` / `PowerInfo`。Overview 与详情页读取**同一份**快照，禁止各自采集、各自缓存。
2. **状态五态**：每个指标是 `Metric<T>`（`std::optional<T> value` + `DataStatus`），状态只有 `Loading` / `Available` / `Unavailable` / `Error` / `Stale` 五种。
3. **N/A 规则**：非 `Available` 一律显示 `N/A`，不可省略、不可留空、不可显示 `0`；悬停给出原因（硬件不存在 / 传感器不支持 / 需要管理员 / 采集失败 / 数据过期）。`Stale` 可保留最后有效值，但必须标注过期。
4. **图表断线**：历史曲线遇到空值断开，不得插值伪造。
5. **禁止伪造**：随机数、常数、估算、"用上一个值填补"、把 DEMO 数据当真实数据，全部禁止。DEMO 占位只允许出现在 Phase 1，且必须显式标注，Phase 2 起彻底移除。
6. **无法验证即不可用**：新增指标若无法在目标机器上验证真实取值，就标记为不可用并保留 UI 位置，不要用假数据"让它看起来完整"。

---

## 7. 命名与代码规范

### 7.1 通用

- 编码 UTF-8（无 BOM），缩进 4 空格，不插 Tab；行宽 ≤ 120。
- 文件名 = 主类名：`CpuPage.h` / `CpuPage.cpp`；一个文件一个主类。
- 所有头文件用 `#pragma once`；优先前置声明，减少 include。
- 命名空间：全部代码位于 `namespace pulse`，按层嵌套（`pulse::core`、`pulse::platform`、`pulse::ui`）。
- 面向用户的字符串一律 `tr()` 包裹；**UI 文案为简体中文**（CPU/GPU/SSD 等专业术语、品牌、硬件型号、单位保持英文），源码注释可中文。

### 7.2 C++

| 类别 | 规则 | 示例 |
|---|---|---|
| 类型/类/枚举 | PascalCase | `SystemSnapshot`、`CpuPage` |
| 函数/方法 | camelCase | `sampleOnce()`、`setRefreshInterval()` |
| 成员变量 | `m_` + camelCase | `m_samplerThread` |
| 局部变量/参数 | camelCase | `sampleCount` |
| 常量/constexpr | `k` + PascalCase | `kMaxHistorySamples` |
| 布尔 | `is/has/can/should` 前缀 | `isAvailable()` |
| 宏 | 仅构建期必要，全大写 + 前缀 | `PULSE_ENABLE_TRACE` |
| 枚举值 | PascalCase | `DataStatus::Unavailable` |

- RAII 优先；资源句柄用 `QScopeGuard` / 自定义 RAII 包装（`UniqueHandle`）。
- 所有权：`std::unique_ptr` 表达独占；`QObject` 层级用父子关系表达所有权；裸指针只作为**非拥有**观察者，并且生命周期必须可由代码结构证明。
- 禁止 `new` 后不交给父对象或智能指针；禁止在 UI 代码中手动 `delete`。
- 不用异常做常规控制流；**异常不得跨模块边界、不得在线程函数中逃逸**（线程入口顶层捕获并记录）。
- 所有 `switch` 覆盖 `enum class` 全部分支，不留无 `default` 的漏洞。
- 数值类型：时间戳用 `qint64`（毫秒，自 epoch）；百分比用 `double` 且范围 `[0,100]`；字节数用 `quint64`；容量单位转换只在格式化函数内做。

### 7.3 Qt

- 信号：过去式/事件名（`snapshotReady`、`samplingFailed`）；槽：动宾（`updateSnapshot`）。
- `connect` 优先新式函数指针语法；跨线程显式写 `Qt::QueuedConnection`。
- 布局必须使用 Layout 管理器，禁止硬编码像素坐标；尺寸用 `spacing`/`margins` 常量统一。
- QSS **只允许**存在于 `resources/qss/` 下，由主题管理器统一加载；**禁止**在 C++ 里写 `setStyleSheet("...")` 内联样式，也禁止给单个控件硬编码颜色。
- 颜色/尺寸 token 定义在 `src/ui/theme/Theme.h` 一处，QSS 通过 `@token` 占位符在加载时替换；QPainter 绘制直接读 `Theme`。
- 自定义绘制控件：重写 `paintEvent`，开启 `QPainter::Antialiasing`，不使用 `QStyleOption` 依赖；大量静态图形避免每帧重建（缓存到 `QPixmap` 或 `QPainterPath` 成员）。
- 不使用 `Q_OBJECT` 于非 QObject 类；不为纯数据类加 QObject。
- 禁止 `QApplication::processEvents()`（除极少数模态场景，且需注释说明理由）。

---

## 8. UI 与视觉规则

### 8.1 布局骨架（不可擅自更改）

```text
┌──────────────────────────────────────────────────────────────┐
│ 顶部：品牌 PULSE · 机器名/系统版本 · 采样状态点 · 时间          │
├──────────┬───────────────────────────────────────────────────┤
│ 侧导航   │ 内容区（QStackedWidget，单页切换）                  │
│ OVERVIEW │                                                   │
│ CPU      │   OVERVIEW / CPU / GPU / MEMORY / STORAGE /       │
│ GPU      │   NETWORK / POWER / SETTINGS                      │
│ MEMORY   │                                                   │
│ STORAGE  │                                                   │
│ NETWORK  │                                                   │
│ POWER    │                                                   │
│ SETTINGS │                                                   │
└──────────┴───────────────────────────────────────────────────┘
```

导航顺序固定：OVERVIEW → CPU → GPU → MEMORY → STORAGE → NETWORK → POWER → SETTINGS。不得增删或重排。

**Overview 卡片布局（必须遵守）**

```text
┌──────────────┬──────────────┬──────────────┐
│ CPU          │ GPU          │ MEMORY       │
│ 温度 / 使用率 │ 温度 / 使用率 │ 已用/总量/率  │
├──────────────┼──────────────┼──────────────┤
│ NETWORK      │ STORAGE      │ POWER        │
│ 下载/上传/趋势│ 已用/总容量/率│ 电量/充电/AC  │
└──────────────┴──────────────┴──────────────┘
```

- **3 列 × 2 行，六卡等宽等高**（三列等拉伸、两行等拉伸，最小高 200），整页高度均分。
- 不设"大型卡"：Network 的实时流量趋势图缩入卡片内部绘制。
- 6 张卡**均可点击**跳转到对应详情页。
- 详情页必须各有独立布局（大数值 + 历史曲线 + 指标网格 + 明细列表），不得把首页卡片放大充数。
- 首页除 Network 趋势图外不堆叠长曲线与专业参数。
- 不可用指标占位显示 `N/A`，不隐藏卡片、不改变卡片高度。

### 8.2 配色（单一来源）

| Token | 值 | 用途 |
|---|---|---|
| `background` | `#0B0F14` | 窗口背景 |
| `surface` | `#151C25` | 卡片 / 面板 |
| `secondarySurface` | `#1C2632` | 次级面板、表头/行底、悬停底色 |
| `primary` | `#A3FF5F` | 强调、数据高亮、选中态 |
| `text` | `#E8EDF2` | 主文字 |
| `secondaryText` | `#8B98A8` | 次要文字、坐标轴、单位 |
| `border` | `#28323E` | 1 px 边框、分隔线 |

以上 7 个 token 是**已确认配色**，实现时逐字使用，不得自行"微调"。
网格线颜色如需单独 token，必须先与用户确认后登记（当前未确认前用 `border` 降透明度实现）。

### 8.3 视觉约束

- 深色、低饱和、低对比网格；圆角 4–8 px；1 px 细边框；留白优先于装饰。
- 数字使用等宽字体（如 `JetBrains Mono` / `Cascadia Mono` / `Consolas` 回退链），`font-feature-settings: "tnum"` 效果用等宽字体实现。
- 悬停反馈轻量（边框/背景微变化），过渡 ≤ 120 ms。
- ❌ 大面积渐变、外发光、粒子、复杂入场动画、玻璃拟态、彩色图标墙。
- 不用系统原生控件外观做主视觉；但保留原生行为（键盘、焦点、无障碍）。

---

## 9. CMake 规范

- 现代 CMake：`cmake_minimum_required(VERSION 3.30)`，全部 `target_*` 配置，禁止 `include_directories()` / `link_directories()` / 全局 `CMAKE_CXX_FLAGS` 追加。
- `project(Pulse VERSION 0.1.0 LANGUAGES CXX)`：当前只用 **CXX**（已验证可用）；不得未经验证改成 `C CXX`。
- 依赖用 `target_link_libraries(<tgt> PRIVATE|PUBLIC|INTERFACE Qt6::Widgets)`；依赖必须显式、最小。
- 公共编译选项集中在 `pulse_compile_options`（INTERFACE 目标），包含 `-Wall -Wextra -Wpedantic`、`_WIN32_WINNT=0x0A00`、`WIN32_LEAN_AND_MEAN`、`NOMINMAX`、`UNICODE`、`_UNICODE`、`QT_NO_CAST_FROM_ASCII`、`QT_NO_CAST_TO_ASCII`、`QT_USE_QSTRINGBUILDER`。
- C++20 标准：顶层设置一次 `CMAKE_CXX_STANDARD 20` + `CMAKE_CXX_STANDARD_REQUIRED ON` + `CMAKE_CXX_EXTENSIONS OFF`，或对每个 target 使用 `target_compile_features(<tgt> PUBLIC cxx_std_20)`；**二选一，不得混用**。
- 产物统一输出到 `D:/PulseBuild/<preset>/bin/`（仓库外，不进版本库）。源码路径含非 ASCII 字符，构建目录必须在纯 ASCII 路径（见 §3.1），位置已由用户确认。
- 配置期做工具链校验：编译器必须是 `GNU` 且版本 ≥ 13，否则 `message(FATAL_ERROR)`，防止误用 MSVC 或 GCC 16.2.0。
- 一切可调开关走 `option()` 或 preset `cacheVariables`，保持可复现。

---

## 10. 验证与完成定义（Definition of Done）

任何代码改动在声明"完成"前必须满足：

1. `cmake --build --preset mingw-debug` 与 `--preset mingw-release` 均编译通过，且**没有新增警告**。
2. `ctest --preset mingw-debug` 全部通过；新增逻辑必须带测试。
3. 涉及 UI 的改动：实际启动 `Pulse.exe` 观察过界面（不是"应该能跑"）。
4. 涉及架构/依赖/线程/规范的改动：同步更新对应文档（见附录 A）。
5. 不留下 `TODO` 占位实现、注释掉的代码、调试用 `qDebug()` 残留（应使用分类日志）。
6. 上报结果时给出**实际命令与输出证据**，不得用推测代替验证。
7. **阶段闸门**：只做当前阶段范围内的事。上一阶段未验收通过、或用户未明确确认时，不得开始下一阶段，也不得提前铺后续阶段的代码。

> 发现错误优先修复根因；**禁止**用 `try/catch` 吞掉、用默认值掩盖、用 `#if 0` 绕过。

---

## 11. 工作方式

- 开工前先确认授权级别（见 [WORKFLOW_RULES.md](WORKFLOW_RULES.md)）；只被要求规划或写文档时，不得创建或修改代码与构建文件，也不得构建、运行。
- 动手前先读代码与文档；不要假设 API 或文件存在。
- 一次只做一件事：先让构建通过，再谈功能。
- 不创建"占位空文件"凑结构；目录与文件在真正需要时创建。
- 不重复实现已有能力；发现重复先重构再继续。
- 新增依赖、改变目录结构、改变线程模型、改变数据契约 → **必须先得到用户确认**。
- 严格按阶段推进：一次只交付一个阶段；阶段完成后停下等待验收，**不自动进入下一阶段**。
- 不推翻已经验证可用的代码、配置与构建环境；确需改动先说明理由并取得同意。
- 不确定的 API 行为（尤其是 Win32 计数器语义）以官方文档为准，并在代码注释里给出文档链接。

---

## 附录 A：文档地图

| 文档 | 内容 | 何时更新 |
|---|---|---|
| `WORKFLOW_RULES.md` | Agent 授权级别（L0–L3）、停止机制、代码修改边界、歧义处理 | 授权规则变化时 |
| `AGENTS.md` | 技术开发规则、禁止事项、命名/线程/UI 约束 | 规则本身变化时 |
| `README.md` | 项目简介、技术栈、环境要求、构建运行 | 环境或构建方式变化时 |
| `docs/PROJECT.md` | 产品定位、信息架构、功能范围、阶段摘要 | 范围或页面结构变化时 |
| `docs/REQUIREMENTS.md` | 可验收的功能/非功能需求条目（FR / DA / UI / NF） | 需求变更时（与实现同步） |
| `docs/ARCHITECTURE.md` | 分层、模块职责、数据模型、数据流、线程模型、平台适配 | 结构、接口、数据契约变化时 |
| `docs/DEVELOPMENT.md` | Phase 路线、阶段门禁、工具链、构建命令、测试、排错 | 路线、工具链或流程变化时 |
| `docs/UI_DESIGN.md` | 界面布局、设计 token、组件规范（Phase 1B 冻结版） | 界面规范变化时 |
| `docs/PLAN_1B.md` | Phase 1B 实施计划与任务分解 | 1B 执行过程中 |
| `docs/PLAN_2.md` | Phase 2（CPU & Memory）实施计划与任务分解 | 2 执行过程中 |
| `docs/PLAN_3.md` | Phase 3（GPU）实施计划、数据源分工与聚合语义 | 3 执行过程中 |
| `docs/PLAN_4.md` | Phase 4（Storage & Network）调研、数据源与降级策略 | 4 规划与执行过程中 |
| `docs/PLAN_5.md` | Phase 5（Power）调研、数据源与降级策略 | 5 规划与执行过程中 |
| `docs/PLAN_SETTINGS.md` | 设置页与高温告警设计 | 设置/告警变化时 |
| `docs/PLAN_TASKBAR.md` | 任务栏监控条设计与实现 | 任务栏功能变化时 |
| `docs/PLAN_SPEEDTEST.md` | 网络测速（F4）端点选型、测量口径与验证 | 测速功能变化时 |
| `docs/PLAN_WIFI.md` | Wi-Fi 频段诊断 + 一键切 5GHz 的设计与验证 | 频段功能变化时 |
| `docs/PLAN_F2.md` | NVIDIA 显存监控实施计划与结果 | F2 执行过程中 |
| `docs/GPU_ARCHITECTURE_REVIEW.md` | GPU 多厂商统一采集架构审查与规划（NVIDIA/AMD/Intel、能力矩阵、Provider 优先级） | GPU 架构调整前 |

## 附录 B：待确认决策

以下条目在用户确认前按"建议默认值"执行，确认后应回写到本文件并删除该条：

1. 构建目标拆分（4 个静态库 + 1 个可执行）是否接受。
2. 采样通道：Phase 2–5 单线程，出现慢速 provider（> 50 ms）时再拆慢速通道。
3. 图表完全自绘（禁用 Qt Charts），包含 Overview 的 Network 趋势图。
4. UI 文案为简体中文 + `tr()`；专业术语 / 品牌 / 型号 / 单位保留英文。
5. 默认非管理员运行，需要提权的传感器显示 `Unavailable`（不弹 UAC）。
6. Windows 10 最低支持版本定为 19041（2004）。
7. 是否补充 `danger` / `warning` 状态色与独立 `grid` token（当前未提供，禁止自行发明）。
