# 开发路线与环境

> 本文定义 Pulse 的**阶段路线与验收门禁**，以及构建、调试、测试的具体做法。
> 规则约束见 [AGENTS.md](../AGENTS.md)，产品与页面结构见 [PROJECT.md](PROJECT.md)，需求条目见 [REQUIREMENTS.md](REQUIREMENTS.md)。
> 文中所有路径、版本均在本机**实际验证**（见 §15）。

---

## 1. 当前状态

| 项 | 状态 |
|---|---|
| 当前阶段 | **Phase 2 已完成（待用户验收）**；Phase 3 未开始 |
| 代码 | `src/core/model/`（数据模型头）、`src/ui/`（theme / widgets / pages / mainwindow）、`src/app/DemoSnapshot.{h,cpp}`、`resources/qss/pulse.qss`、`tests/`（7 个 Qt Test 套件） |
| 可运行产物 | `D:/PulseBuild/<preset>/bin/Pulse.exe`（8 页界面，DEMO 数据，标题 `Pulse`） |
| 下一步 | 等待用户验收 1A；通过后再授权 1B |

**阶段门禁（硬规则）**

1. 进入 Phase *N* 的前提：Phase *N−1* 的验收项**全部通过**，且用户**明确确认**。
2. 每个阶段结束必须：Debug + Release 构建通过 → 测试通过 → 实际运行验证 → 更新相关文档。
3. **禁止**在上一阶段未验收时自动进入下一阶段，也禁止提前为本阶段之外的阶段铺代码。
4. 阶段内发现的问题优先在当前阶段修完，不带着已知缺陷进入下一阶段。

---

## 2. 开发路线总览

| 阶段 | 主题 | 数据 | 主要页面 | 产出 |
|---|---|---|---|---|
| **P0** | 项目初始化 | — | — | 规范 + 架构 + 路线文档 ✅ |
| **P1A** | Foundation | 无 | — | 构建骨架 + 可启动空窗口 ✅（待验收） |
| **P1B** | UI Development | 无 | 全部 8 页 | 完整界面骨架 ✅（待验收） |
| **P2** | CPU & Memory Monitoring | 真实 | OVERVIEW / CPU / MEMORY | 首批真实指标 + 采样链路 |
| **P3** | GPU Monitoring | 真实 | OVERVIEW / GPU | GPU 指标 + 厂商适配层 |
| **P4** | Storage & Network Monitoring | 真实 | OVERVIEW / STORAGE / NETWORK | 存储与网络指标 |
| **P5** | Power Monitoring | 真实 | OVERVIEW / POWER | 电源/电池指标 |

依赖关系：P1A → P1B → P2 → P3 → P4 → P5 严格串行。P2 建立的采样链路是 P3–P5 的公共基础，**不允许**为某个后续阶段另起采集通路。

> Phase 1 拆成 1A / 1B 两个内部步骤，各自独立验收，目的是**避免一次性生成大量代码**。
> 1A 只做"能构建、能启动"的地基；1B 才做界面。

---

## 3. Phase 1：UI & Dashboard

**目标**：完成 Pulse 的基础桌面 UI 与页面结构。这是"壳 + 布局 + 视觉"，不含任何硬件采集。

Phase 1 拆成两个内部步骤，**分别验收**，目的是避免一次性生成大量代码。

### 3.1 Phase 1A：Foundation（✅ 已完成，待用户验收）

**目标**：让项目"能配置、能构建、能启动一个空窗口"，不做任何界面。

**任务**

- 创建 `CMakeLists.txt`：顶层入口，C++20，`project(... LANGUAGES CXX)`，`pulse_compile_options`（INTERFACE），Qt6 Widgets，产物目录。
- 创建 `CMakePresets.json`：`mingw-debug` / `mingw-release`，固化 Qt / GCC / Ninja 路径与 `compile_commands.json`。
- 建立基础目录：`src/{app,core,platform,hardware,ui}`、`src/ui/{mainwindow,pages,widgets,theme}`、`resources/{qss,icons,fonts}`、`tests`、`cmake`。
- 配置 Qt Widgets：`find_package(Qt6 6.12 REQUIRED COMPONENTS Widgets)` + `qt_standard_project_setup()`（含 AUTOMOC）。
- 创建最小 MainWindow：`pulse::ui::MainWindow`（`Q_OBJECT`），1280×720（最小 960×600），居中 `PULSE` 占位。
- Debug / Release 双构建。
- 实际启动空窗口确认。

**约束**

- 只创建 `pulse_ui`（STATIC）与 `pulse`（EXE）两个目标；`pulse_core` / `pulse_platform` / `pulse_hardware` 等到有真实源码再建。
- 不建空的目标、不铺占位空文件。
- 不做 Sidebar、TopBar、任何页面、任何图表、任何主题/QSS、任何采集。

**验收**

- `cmake --preset mingw-debug` 与 `mingw-release` 均配置成功。
- 两个 preset 均构建通过，且**零新增警告**。
- `Pulse.exe` 能启动，窗口标题正确，最小尺寸生效。
- Debug 带控制台、Release 为 GUI 子系统（不弹控制台）。
- 构建目录位于纯 ASCII 路径（源码路径含中文时 moc 无法写入，见 §14 排错手册）。

**1A 实测结果（2026-11-05）**

| 项 | 结果 |
|---|---|
| `cmake --preset mingw-debug` | 成功；CXX = GNU 13.1.0（`D:/Qt/Tools/mingw1310_64/bin/g++.exe`）；构建目录 `D:/PulseBuild/mingw-debug` |
| Debug 构建 | 8 步全部成功，**0 warning**；产物 1.80 MB |
| `cmake --preset mingw-release` | 成功；构建目录 `D:/PulseBuild/mingw-release` |
| Release 构建 | 8 步全部成功，**0 warning**；产物 97 KB |
| Debug 启动 | 进程存活、窗口标题 `Pulse`、窗口句柄有效；PE 子系统 = 3（Console） |
| Release 启动 | 进程存活、窗口标题 `Pulse`、窗口句柄有效；PE 子系统 = 2（GUI，无控制台） |
| Qt DLL | `Qt6Widgets / Qt6Core / Qt6Gui` 全部来自 `D:\Qt\6.12.0\mingw_64\bin`，`Qt6Core.dll` FileVersion = 6.12.0.0 |
| MinGW 运行库 | `libstdc++-6 / libgcc_s_seh-1 / libwinpthread-1` 全部来自 `D:\Qt\Tools\mingw1310_64\bin`，无 DLL 混用 |
| 关闭 | 向窗口发送 WM_CLOSE → 进程退出，exit code 0 |
| 构建目录 | `D:/PulseBuild/<preset>`（仓库外 ASCII 路径；仓库内 `build/` 因 moc 限制不可用，见 §9.3） |

### 3.2 Phase 1B：UI Development（✅ 已完成，待用户验收）

**目标**：在 1A 的地基上做出完整界面骨架，仍然**不接真实数据**。

**任务**

- `Sidebar` 与 `TopBar`。
- Overview 仪表盘：六卡 **3 列 × 2 行、等宽等高**（Network 趋势图缩入卡片内部，不设大型卡）。
- 六个硬件详情页：各自独立布局，不是首页卡片的复制放大。
- `Settings` 页骨架。
- 页面导航（`QStackedWidget` 切换）与**卡片点击跳转**。
- `QPainter` 图表组件 `LineChart`（`Axis` / `Spark` 双模式），空值断线。
- 主题：`Theme` token + 单一 QSS 文件（配色见 AGENTS §8.2）。
- UI 视觉验收。

**约束**

- 不接入真实硬件数据；不实现任何 Windows 硬件 API；不实现后台采集线程。
- 不使用随机数冒充真实数据；未实现字段显示 `N/A` / `Unavailable`，或明确标注 `DEMO` 的静态占位值。
- Overview 必须遵守 PROJECT §3.1 的定位与卡片规格。
- 建议实现顺序：Theme/QSS → 主窗口骨架（TopBar + Sidebar + 空内容区）→ Overview → 6 个详情页 → Settings → 图表组件 → 视觉打磨。每完成一步都保持可构建、可启动。

**验收**

- 程序可启动，所有页面正常显示，无崩溃。
- 左侧导航切换正常；空白/异常状态不导致崩溃。
- 首页 6 张硬件卡片均能跳转到对应详情页。
- 窗口缩放正常（1280×720 / 1920×1080 / 最小尺寸），UI 无明显溢出、无文字截断。
- Debug 与 Release 均构建通过、无新增警告。
- 视觉符合深色基调与 token 约束。

---

## 4. Phase 2：CPU & Memory Monitoring

**目标**：打通"采集 → 快照 → 缓存 → 页面"的真实数据链路，先覆盖 CPU 与 Memory。

**任务**

- 建立采样线程（`MonitorService` + `SamplerWorker`）、`SystemSnapshot`、`SnapshotStore`。
- CPU：使用率（总）、型号、核心数、线程数、当前频率（**需确认采集口径与准确性**）。
- CPU 温度：采用 **ACPI thermal zone**（PDH `\Thermal Zone Information(\_TZ.TZ0)\High Precision Temperature`，无需管理员、无第三方依赖）；UI 必须标注 `ACPI THERMAL ZONE`，**不得**称为核心或封装温度；计数器缺失、采样失败或读数超出 −40…150 °C 时 `Unavailable` 并给出原因。
- Memory：总物理内存、已用、可用、使用率（`GlobalMemoryStatusEx`）。
- 页面联动：真实数据同时用于 Overview 的 CPU/Memory 卡片、CPU 页、MEMORY 页。
- 历史曲线接 `SnapshotStore` 的有界环形缓存。
- 数据状态五态（`Loading/Available/Unavailable/Error/Stale`）在 UI 生效。

**技术方向**：Windows PDH（`PdhAddEnglishCounterW`）、`CallNtPowerInformation`、`GlobalMemoryStatusEx`、注册表 / `GetLogicalProcessorInformationEx`。

**验收**

- CPU 使用率与任务管理器**合理对照**（同量级，允许口径差异但必须能解释）。
- Memory 数据与 Windows 系统信息对照一致。
- 数据刷新稳定（1 s 周期无跳变堆积）；UI 不阻塞。
- 采集失败时状态正确显示，不显示 0、不崩溃。
- 历史缓存有界（300 点），长跑无内存增长。

---

## 5. Phase 3：GPU Monitoring

**目标**：接入 GPU 真实数据。优先支持 NVIDIA，架构上为 AMD / Intel 留扩展位。

**任务**

- GPU 型号/显存总量：DXGI；使用率：PDH `GPU Engine` 按 LUID 聚合（标注 `PDH GPU ENGINE AGGREGATE`）；显存占用：PDH `GPU Adapter Memory`。
- 温度/功耗/风扇/频率：NVML 动态加载（仅 NVIDIA，缺失即 `N/A`，每项独立降级）；Intel 只提供通用能力。
- Overview GPU 卡片、GPU 详情页、GPU 历史曲线联动。
- 厂商适配层落地：`SensorBackend` + 运行时动态加载（NVML / ADLX，Intel 后续评估）。

**技术方向**：Windows GPU Performance Counters / PDH；NVIDIA NVAPI；AMD ADLX；Intel 相关接口（后续评估）。

**约束**

- 不假设所有 GPU 支持相同传感器。
- **显存占用 ≠ GPU 核心使用率**，两者不可混用。
- 不能把某一家厂商 SDK 当作所有显卡的通用方案。
- 每项数据必须标明是否真实可用；缺失即 `Unavailable`。

**验收**

- 能正确识别本机支持的 GPU。
- 可用指标稳定采集；不支持的指标正确显示 `Unavailable`。
- 采集失败不导致整个软件崩溃。
- CPU / Memory 既有功能不受影响。

---

## 6. Phase 4：Storage & Network Monitoring

**目标**：接入硬盘与网络监控。

**Storage 任务**

- 型号、类型（SSD/HDD）、总容量、已用、剩余、实时读速、实时写速、温度（支持时）、SMART 健康（支持时）。
- 技术方向：Windows Storage API、`DeviceIoControl`、SMART、必要的系统接口。

**Storage 约束**

- 区分**物理硬盘**与**逻辑分区**。
- 明确 Overview 容量统计口径（待决策，见 AGENTS 附录 B）。
- 不支持 SMART 的设备正常显示 `Unavailable`。
- 避免高频、不必要的探测（温度/SMART 走慢速通道）。

**Network 任务**

- 网卡名称、类型、连接状态、实时下载/上传速率、累计下载/上传流量。
- 技术方向：`GetIfTable2`、IP Helper API；速率由相邻采样累计字节差值计算。

**Network 约束**：必须处理网卡断开、重连、多网卡、网卡切换、计数器重置、采样间隔变化。

**验收**

- 硬盘容量与资源管理器合理一致（允许 GiB 进位差异）。
- 读写速度采集正常；无 IO 时读数合理（不是固定 0 也不是乱跳）。
- 网络上下行速率与实际网络活动合理一致。
- 多网卡场景下行为明确且与文档一致。
- 页面刷新正常；不影响前三个阶段已有功能。

---

## 7. Phase 5：Power Monitoring

**目标**：接入电源与电池状态。

**任务**

- 电池电量、充电状态、外接电源状态、当前功率（支持时）、电池健康度（支持时）、其他合理信息。
- 技术方向：`GetSystemPowerStatus`、Windows Power API、必要的电池设备接口。
- Overview Power 卡片与 POWER 详情页联动。

**约束**

- 台式机无电池时显示"无电池"状态，**不得显示 0%**。
- 功率与健康度并非所有设备可读。
- 必须正确处理充电 / 放电 / 满电 / 仅外接电源四种状态。

**验收**

- 电池状态识别正确；插拔电源后充电/放电状态正确切换。
- 台式机无电池场景正常，无异常指标。
- 不可用指标显示正确。
- 不影响前面所有阶段已有功能。

---

## 8. 环境基线

| 组件 | 路径 | 版本（实测） |
|---|---|---|
| OS | — | Windows 10 家庭中文版 10.0.19045（12 逻辑核） |
| Qt | `D:/Qt/6.12.0/mingw_64` | 6.12.0 |
| MinGW-w64 | `D:/Qt/Tools/mingw1310_64` | GCC/G++ 13.1.0（x86_64-posix-seh-rev1） |
| CMake | `D:/Qt/Tools/CMake_64/bin/cmake.exe` | 3.30.5 |
| CTest | `D:/Qt/Tools/CMake_64/bin/ctest.exe` | 3.30.5 |
| Ninja | `D:/Qt/Tools/Ninja/ninja.exe` | 1.12.1 |
| GDB | `D:/Qt/Tools/mingw1310_64/bin/gdb.exe` | 随 MinGW 提供 |
| windeployqt | `D:/Qt/6.12.0/mingw_64/bin/windeployqt.exe` | 6.12.0 |

**不可替代**：不得使用 MSVC、Visual Studio、其他 Qt 版本、`D:\mingw64` 下的 GCC 16.2、系统自带 CMake。
**不要重复安装或"修复"已经配置好的开发环境**——环境已验证可用。

---

## 9. 终端环境准备（必读）

### 9.1 PATH 中必须包含的两个目录

```powershell
$env:PATH = 'D:\Qt\Tools\mingw1310_64\bin;D:\Qt\6.12.0\mingw_64\bin;' + $env:PATH
```

- `D:\Qt\Tools\mingw1310_64\bin`：**必需**。`g++.exe` 派生的 `cc1plus.exe` 依赖该目录的运行库 DLL；缺失时编译**静默失败**（退出码 `-1073741515` / `0xC0000135`，无错误文本）。
- `D:\Qt\6.12.0\mingw_64\bin`：运行时加载 `Qt6Core.dll` 等，以及 `windeployqt`。

### 9.2 显式指定工具

- 一律用绝对路径调用 CMake / Ninja，或在 preset 中固化。
- **必须显式传 `CMAKE_CXX_COMPILER`**：本机实测 CMake 3.30.5 在自动探测 C++ 编译器阶段会崩溃（`0xC0000409`，无输出）；显式指定后正常。
- 中文路径导致控制台乱码时执行 `chcp 65001`（仅显示问题，不影响构建）。

### 9.3 中文路径与 moc（已知限制，1A 时需处理）

源码位于 `D:\Agent项目开发\Pulse`（含中文）。已实测：

- `moc.exe` **无法向含非 ASCII 字符的路径写出 `.cpp`**：`moc: Cannot create ... Error: Invalid argument`。
- 同一份源码、同样参数，输出改到 ASCII 路径则**成功**。
- 源码留在中文路径本身没问题：moc **读取**中文路径正常，`g++` 编译、`ninja` 调度也正常；失败只发生在 Qt 工具**写**中文路径时。

**决定（Phase 1A 已实施）**：采用方案 1 —— 构建目录放在仓库外的纯 ASCII 路径 `D:/PulseBuild/<preset>`，源码保持现状。仓库内不创建 `build/`。

> 若将来希望构建目录回到仓库内，需先整体迁移仓库到 ASCII 路径（方案 2），并与用户确认。当前不启用。

---

## 10. 构建

### 10.1 输出约定

| 项 | 约定 |
|---|---|
| 构建根目录 | `D:/PulseBuild/<presetName>/`（仓库外 ASCII 路径，不进版本库；原因见 §9.3） |
| 可执行文件 | `D:/PulseBuild/<presetName>/bin/Pulse.exe` |
| 静态库 | `D:/PulseBuild/<presetName>/lib/` |
| 测试 | `D:/PulseBuild/<presetName>/bin/tests/`（Phase 1B 起） |
| 编译数据库 | `D:/PulseBuild/<presetName>/compile_commands.json` |

### 10.2 CMakePresets.json（Phase 1A 已创建）

实际文件见仓库根目录 `CMakePresets.json`，核心配置：

```json
{
  "version": 6,
  "cmakeMinimumRequired": { "major": 3, "minor": 30, "patch": 0 },
  "configurePresets": [
    {
      "name": "base",
      "hidden": true,
      "generator": "Ninja",
      "binaryDir": "D:/PulseBuild/${presetName}",
      "cacheVariables": {
        "CMAKE_PREFIX_PATH": "D:/Qt/6.12.0/mingw_64",
        "CMAKE_CXX_COMPILER": "D:/Qt/Tools/mingw1310_64/bin/g++.exe",
        "CMAKE_MAKE_PROGRAM": "D:/Qt/Tools/Ninja/ninja.exe",
        "CMAKE_EXPORT_COMPILE_COMMANDS": "ON"
      }
    },
    { "name": "mingw-debug", "inherits": "base", "cacheVariables": { "CMAKE_BUILD_TYPE": "Debug" } },
    { "name": "mingw-release", "inherits": "base", "cacheVariables": { "CMAKE_BUILD_TYPE": "Release" } }
  ],
  "buildPresets": [
    { "name": "mingw-debug", "configurePreset": "mingw-debug" },
    { "name": "mingw-release", "configurePreset": "mingw-release" }
  ],
  "testPresets": [
    {
      "name": "mingw-debug",
      "configurePreset": "mingw-debug",
      "output": { "outputOnFailure": true },
      "execution": { "jobs": 12 }
    }
  ]
}
```

> 项目 `project(...)` 使用 **`LANGUAGES CXX`**（已验证可用），不要未经确认改成 `C CXX`。
> `binaryDir` 必须是纯 ASCII 路径（§9.3），当前固定为 `D:/PulseBuild/${presetName}`；不要改回仓库内的 `out/build`。

### 10.3 常用命令

```powershell
$env:PATH = 'D:\Qt\Tools\mingw1310_64\bin;D:\Qt\6.12.0\mingw_64\bin;' + $env:PATH
$cmake = 'D:\Qt\Tools\CMake_64\bin\cmake.exe'

& $cmake --preset mingw-debug
& $cmake --build --preset mingw-debug
& $cmake --build --preset mingw-release
& 'D:\Qt\Tools\CMake_64\bin\ctest.exe' --preset mingw-debug
D:\PulseBuild\mingw-debug\bin\Pulse.exe
```

发布构建：`--preset mingw-release`。便携化用 `windeployqt`（仅打包时用，不进入日常流程）。

---

## 11. VS Code

**扩展**：`ms-vscode.cpptools`、`ms-vscode.cmake-tools`、（可选）`twxs.cmake`。

**`.vscode/settings.json` 要点**

```json
{
  "cmake.useCMakePresets": "always",
  "cmake.configureOnOpen": false,
  "C_Cpp.default.compilerPath": "D:/Qt/Tools/mingw1310_64/bin/g++.exe",
  "C_Cpp.default.cppStandard": "c++20",
  "C_Cpp.default.intelliSenseMode": "windows-gcc-x64",
  "C_Cpp.default.configurationProvider": "ms-vscode.cmake-tools",
  "files.encoding": "utf8",
  "files.eol": "\n",
  "editor.rulers": [120]
}
```

- Kit 只选 `MinGW GCC 13.1.0`（`D:/Qt/Tools/mingw1310_64/bin/g++.exe`），**绝不选 MSVC**。
- 调试用 gdb：`miDebuggerPath` 指向 `D:/Qt/Tools/mingw1310_64/bin/gdb.exe`，并在 `environment` 中把两个 Qt/MinGW `bin` 目录放进 `PATH`（否则启动缺 DLL）。

---

## 12. 测试

- 框架：**Qt Test**（`Qt6::Test`），不引入 Catch2 / GoogleTest。
- 命名：`tst_<模块>_<主题>`，如 `tst_core_seriesring`、`tst_core_units`、`tst_core_monitor`。
- 必测：`Metric`/`DataStatus` 不变式、`SeriesRing` 环形覆盖与空值、`Units` 格式化与 `N/A`、采样调度（Fake provider）、失败→状态映射。
- 不测：真实 PDH/DXGI 返回值、SMART 权限行为、像素级外观（改人工验证）。
- 单元测试**不得触碰真实硬件**；硬件一律通过 `I*Provider` 注入 Fake。
- 线程相关用 `QSignalSpy` + `QTRY_COMPARE`，禁止 `QTest::qSleep` 硬等。
- 运行：`ctest --preset mingw-debug`（单测加 `-R <name> -V`）。

---

## 13. 代码风格与日志

- 命名、格式、Qt 用法见 AGENTS §7；配色/布局见 AGENTS §8。
- 编码 UTF-8（无 BOM）、LF、4 空格、行宽 120、文件末尾空行。
- 分类日志：`pulse.core` / `pulse.platform` / `pulse.hardware` / `pulse.ui` / `pulse.app`。
- 临时排查：`$env:QT_LOGGING_RULES = 'pulse.*.debug=true'`；提交前移除临时 `qDebug`。
- Win32 失败必须记录 `GetLastError()` 数值 + `FormatMessageW` 文本。

---

## 14. 排错手册

| 现象 | 原因 | 处理 |
|---|---|---|
| 编译瞬间失败、无输出、退出码 `-1073741515` | PATH 缺 MinGW `bin`，`cc1plus` 找不到运行库 | 按 §9.1 设置 PATH |
| CMake 配置崩溃（`0xC0000409`，无输出） | 自动探测编译器所致 | 显式传 `CMAKE_CXX_COMPILER`（preset 已固化） |
| `Could NOT find Qt6` | `CMAKE_PREFIX_PATH` 未指向 Qt | 用 preset，或显式指定 Qt 路径 |
| `CMAKE_MAKE_PROGRAM is not set` | PATH 无 ninja 且未指定 | preset 已指定 |
| `moc: Cannot create <含中文的路径>` | moc 无法写入非 ASCII 路径 | 构建目录必须在 ASCII 路径（§9.3），用 preset 即可 |
| 启动即退出 / 缺 `Qt6Core.dll` | 运行时找不到 Qt DLL | 把 Qt `bin` 加入 PATH，或 `windeployqt` |
| `undefined reference to __imp_...` | 混用 MSVC 库或其他 MinGW | 检查 kit 与编译器，删对应构建目录重建 |
| QSS 修改无效果 | 资源未重编译或路径错误 | 检查 `pulse.qrc`、重新构建 |
| 中文路径输出乱码 | 控制台非 UTF-8 | `chcp 65001` |
| 换 preset 后缓存冲突 | 复用同一构建目录 | 删除 `D:/PulseBuild/<preset>` 重新配置 |
| `PdhAddEnglishCounterW` 失败 | 误用本地化计数器名 | 一律用 English 计数器 API |
| 重复 `cmake --preset` 崩溃（`0xC0000409`，仅第二次起） | CMake 3.30.5 + Qt 6.12 组件包在复用缓存时退出阶段崩溃（与中文路径无关，ASCII 目录同样复现） | 配置一律加 `--fresh`：`cmake --preset mingw-debug --fresh`；改了 CMake 文件后先 `--fresh` 再 `--build` |
| 中文文档变乱码（如 `妗岄潰纭欢`） | Windows PowerShell 5.1 的 `Get-Content` 把无 BOM 的 UTF-8 当 GBK 解码，再 `Set-Content -Encoding utf8` 存回，形成双重编码 | 读写含中文的文件一律用 .NET：`[IO.File]::ReadAllText($p,[Text.Encoding]::UTF8)` + `[IO.File]::WriteAllText($p,$s,(New-Object Text.UTF8Encoding($false)))`；不要用 `Get-Content`/`Set-Content` 做读-改-写 |
| 新写的 `src/core/**.{h,cpp}` 提交后不在仓库里 | `.gitignore` 的 `core` / `core.*` 规则（本意是 Linux core dump）匹配了 `src/core/` 目录 | 规则必须锚定根目录：`/core`、`/core.*`；改动后 `git check-ignore -v <文件>` 复核 |

---

## 15. 实测记录

### 15.1 环境验证（2026-11-04）

| 验证项 | 方式 | 结果 |
|---|---|---|
| CMake / Ninja / GCC / Qt 版本 | `--version`、`qmake -query QT_VERSION` | 3.30.5 / 1.12.1 / 13.1.0 / 6.12.0 ✅ |
| C++20 支持 | `g++ -std=c++20` + `std::optional` | `__cplusplus=202002` ✅ |
| Qt Widgets 最小工程 | find_package + 链接 + `-platform offscreen` 运行（**无 Q_OBJECT**，未触发 moc） | 配置 3.4 s、构建 4 步、运行 exit 0 ✅ |
| 无 MinGW `bin` 时编译 | 绝对路径调用 g++ | 静默失败，exit `-1073741515` ⚠️ |
| CMake 自动探测编译器 | 不传 `CMAKE_CXX_COMPILER` | 崩溃 `0xC0000409` ⚠️ |
| 中文路径下的 moc | `moc -o <中文路径>` vs `moc -o <ASCII 路径>` | 中文路径失败、ASCII 成功 ⚠️ |

> 结论：工具链可用。三个 ⚠️ 项（PATH、自动探测编译器、中文路径 moc）是**必须遵守的操作前提**，不是待修复缺陷；Phase 1A 落地时按 §9.3 处理构建目录位置。
### 已知问题：修改 CMakeLists 后配置崩溃

在本机偶发：改过 `CMakeLists.txt` / `src/*/CMakeLists.txt` 后，`cmake --preset` 可能在编译器/工具探测阶段直接崩溃（退出码 `0xC0000409`，无错误输出）。

处理：删除或改名对应的构建目录后重新配置即可（缓存损坏，不是项目代码问题）。

```powershell
Rename-Item D:/PulseBuild/mingw-debug D:/PulseBuild/mingw-debug-old
cmake --preset mingw-debug
```