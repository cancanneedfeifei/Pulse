# Pulse 会话交接文档

> 生成时间：2026-11-23
> 用途：开启新会话时先读本文件，即可恢复上下文，无需重读全部历史对话。

---

## 1. 项目与规则

| 项 | 内容 |
|---|---|
| 项目 | **Pulse** — Windows 10/11 桌面硬件实时监控软件 |
| 路径 | `D:\Agent项目开发\Pulse`（含中文，构建目录必须在 ASCII 路径） |
| 技术栈 | C++20 / Qt 6.12.0 Widgets / QSS / QPainter / CMake 3.30.5 / Ninja / MinGW GCC 13.1.0 |
| 禁止 | MSVC、QML/Qt Quick、Qt Charts、数据库、网络服务、第三方 UI 库、Win32 写进 `pulse_core` |
| 产物 | `D:/PulseBuild/<preset>/bin/Pulse.exe` |

**工作流规则（必须遵守）**

1. 规划 ≠ 授权；没有明确指令不写代码、不构建、不运行。
2. 阶段闸门：完成一个阶段后停下等验收。
3. **推送必须逐次获得明确命令**；平时只做本地提交。
4. 每阶段要给出：改动文件、实际命令输出、测试结果、构建结果、未解决问题。
5. 数据真实性：不可用就显示 `N/A`，禁止填 0 / 估算 / 上次值。

**构建与验证**

```powershell
$env:PATH = 'D:\Qt\Tools\mingw1310_64\bin;D:\Qt\6.12.0\mingw_64\bin;D:\Qt\Tools\Ninja;D:\Qt\Tools\CMake_64\bin;' + $env:PATH
cmake --preset mingw-debug
cmake --build --preset mingw-debug
cmake --build --preset mingw-release
ctest --preset mingw-debug
```

---

## 2. 架构速览

```
pulse_core (STATIC, Qt6::Core)
   ↑ pulse_platform (Win32: PDH/SetupAPI/DXGI/IP Helper)
   ↑ pulse_hardware (NVML 动态加载)
   ↑ pulse_ui (Widgets，只依赖 core)
   ↑ pulse (exe，main.cpp 是唯一装配点)
```

**采样数据流**

```
SamplerWorker(QThread, 默认 1 Hz，可配置 500–5000 ms)
  └─ MonitorService::snapshotReady (QueuedConnection)
       └─ SnapshotStore::append（环形缓冲 300 点 ≈ 5 分钟）
            └─ snapshotAppended
                 ├─ MainWindow::setSnapshot  → 各页 setSnapshot
                 ├─ MainWindow::setHistory   → 各页 applyHistory（曲线）
                 ├─ TrayController::updateSnapshot（托盘 tooltip）
                 └─ TemperatureAlert::check → 超阈值时托盘气泡
```

**GPU 多厂商架构**

- `GpuDeviceKey{name, vendorId, deviceId, luidLow, luidHigh, vendorOrdinal, hasPciIdentity, pciBus/pciDevice/pciFunction}`
- 设备身份：`assignPciIdentities()` 只在 `(VendorId, DeviceId, SubSysId)` 唯一时分配 PCI BDF
- `GpuProvider` 持有多个 `IGpuSensorBackend`，按 vendorId 注册顺序取第一个匹配
- NVML：`LoadLibraryW` 动态加载，PCI BDF 匹配；`nvmlPciInfo_t` ABI 用 `static_assert` 锁定
- 通用层：DXGI 枚举 + PDH `GPU Engine` / `GPU Adapter Memory`

**历史曲线（F1）**

- `HistorySeries{timestampsMs, values(optional)}`，`window(nowMs, windowMs)` **按真实时间戳**切片
- `HistorySnapshot` 是页面用的纯数据载体；`SnapshotStore::historySnapshot()` 一次构建
- 页面只消费 `HistorySnapshot`，不直接访问 store
- 曲线控件 `LineChart`：Spark/Axis 两种模式，X 轴时间标签，空态提示，缺失点断线

**设置与告警（F3）**

- `core::AppSettings`（纯数据）+ `core::AppSettingsStore`（`QSettings("Pulse","Pulse")` → `HKCU\Software\Pulse\Pulse`）
- `SettingsPage`：左分区导航（主界面/任务栏/监控项/告警阈值/关于）+ 右侧卡片，**改动立即生效**
- `core::TemperatureAlert`：纯逻辑，输入快照+时间，输出是否提醒（含冷却），可离线单测
- 托盘菜单「任务栏监控」与设置页双向同步

---

## 3. 本会话完成的工作（按时间顺序）

| 提交 | 内容 |
|---|---|
| `7cffabc` | **P7 GPU 多设备选择器**：顶部按钮切换 Intel/NVIDIA，deviceKey 恢复选择，切换不重新采集 |
| `5c81da3` | **F1 实时历史曲线**：HistorySeries/HistorySnapshot/SnapshotStore 扩展、LineChart 时间轴、RangeSelector、五个页面接入 |
| `eb47b4e` | **F2 显存监控**：NVML `nvmlDeviceGetMemoryInfo`，显存区块（数值+BarMeter+剩余），显存历史曲线 |
| `b24c306` | **F2 显存温度**：`nvmlDeviceGetFieldValues` + `NVML_FI_DEV_MEMORY_TEMP=82`，ABI static_assert，状态映射 |
| `400fa1f` | 移除显存历史曲线（用户决定） |
| `7dca1c2` | 移除温度历史曲线（用户决定） |
| `cd7074e` | **修复曲线不显示**：`window()` 传参单位错误（秒当毫秒用） |
| `3794b78` | **任务栏监控条**：无边框/透明/置顶/鼠标穿透，贴任务栏 |
| `d77f015` | 任务栏条改为贴任务栏上沿、右对齐、去掉网络项、加文字投影 |
| `a81856a` | 移除托盘悬停温度卡片（`TemperaturePopup` + `tst_tray`） |
| `097f873` | 修复任务栏条关闭后 1.5 秒又自动出现（`setActive` 状态） |
| `04459a7` | **修复滚动条滑块卡在顶部**：补全 `sub-page/add-page/arrow` QSS 规则 |
| `5308d60` | **品牌图标**：新 Logo → 多尺寸 PNG + ICO + RC，窗口/托盘/exe 图标 |
| `6ab9677` | **设置页重构 + 高温告警**：5 分区、QSettings 持久化、TemperatureAlert 完整链路 |
| `b3e7219` | 任务栏条在全屏游戏下回退到屏幕底部条带 |
| `6261993` | **（外部会话提交，非本会话）** 存储页按磁盘切换选择器 |

---

## 4. 当前仓库状态

```
分支: main，本地领先远程 2 个提交
未推送: b3e7219（全屏回退）、6261993（存储页磁盘选择器）
远程 HEAD: 6ab9677
工作区: 干净
```

- 测试：**23 个测试套件全部通过**（`ctest --preset mingw-debug`）
- Debug / Release 均 0 warning
- 源码 105 个 `.cpp/.h`，测试 23 个 `tst_*.cpp`，文档 14 个

**新会话第一步建议**：先 `git log --oneline -5` + `git status` 确认上面两个提交是否已被推送，避免重复。

---

## 5. 本机环境实测事实

| 项 | 值 |
|---|---|
| 系统 | Windows 10 22H2 build 19045.6466 |
| CPU | i5-11260H（6C/12T） |
| 核显 | Intel UHD Graphics `8086:9A68`（驱动 27.20.100.9365，无 IGCL） |
| 独显 | RTX 3050 Laptop `10DE:25A2`，4 GiB，LUID 0x17512，BDF 1:0.0 |
| 驱动 | NVIDIA 462.75（2021） |
| 屏幕 | 1920×1080 @60Hz，BOE 面板 |
| 机型 | HASEE / Clevo `NH5x_NH7x_HHx_HJx_HKx`，Insyde BIOS 1.07.04 |

**结论性事实**

- **无独显直连（Optimus）**：`nvidia-smi display_active=Disabled`，桌面由 Intel 驱动；此准系统无 MUX
- **显存温度不支持**：NVML 返回 `nvmlReturn=3 (NOT_SUPPORTED)`，与 `nvidia-smi` 的 `Memory Current Temp: N/A` 一致
- 显存：总 4 GiB / 已用约 0.1–0.9 GB（NVML）
- 风扇转速 NVML 不支持（`-1`）
- 60Hz 屏幕下 Optimus 的 5–10% 性能损失基本不可见

---

## 6. 踩过的坑（新会话别再踩）

| 问题 | 说明与解法 |
|---|---|
| **CMake 配置崩溃 `0xC0000409`** | 改过任何 `CMakeLists.txt` 后偶发；删/改名构建目录重新 configure 即可（缓存损坏，非代码问题），已记录在 `docs/DEVELOPMENT.md` |
| Release 链接 `Permission denied` | `Pulse.exe` 被占用；先 `Stop-Process -Name Pulse` |
| 强杀 Pulse 产生**托盘伪图标** | 系统行为，鼠标划过即消失；不是 bug。优雅退出走托盘菜单 |
| 曲线全空 | 曾因 `window()` 传秒而非毫秒；`HistorySeries::window` 参数是**毫秒** |
| 滚动条滑块卡顶部 | QSS 必须同时定义 `add-line/sub-line/up-arrow/down-arrow/add-page/sub-page` |
| 复选框无勾 | 需要 `image: url(:/icons/check.svg)`，仅有背景色看不出选中 |
| 独占全屏游戏无法覆盖 | 平台限制（绕过 DWM），只能让游戏用无边框窗口 |
| 截图取不到 Pulse 窗口 | 前台锁导致 `CopyFromScreen` 抓到别的窗口；用 `PrintWindow(hdc, 2)` 或 `SetForegroundWindow` 后校验 `GetForegroundWindow()` |
| 截图尺寸不对（如 199×34） | 未设置 DPI 感知；先 `SetProcessDpiAwarenessContext(-4)` 再取屏幕尺寸 |
| PowerShell 写 C++ 代码被引号破坏 | 不要用多行单引号字符串；用 `@'...'@` here-string，且避免 `'f'` 这类字符在单引号串中 |
| UI 自动化点不动设置页分区 | `SelectionItemPattern.Select()` 只改选中不改 currentRow；鼠标真实点击需先 `SetForegroundWindow` 并校验 |

---

## 7. 已知限制与待办

**明确未实现**

1. **原 P4 剩余部分**：`QueryVideoMemoryInfo`（进程显存预算）、共享内存已用、UI 区分专用/共享
2. **P6 Intel 后端**：本机驱动无 IGCL；PDH 只有引擎/显存，拿不到温度/功耗/频率
3. **P5 AMD 后端**：需真实 AMD 机器 + ADLX SDK 许可确认
4. **负载/磁盘/网络速率告警**：当前只有温度告警
5. **开机自启、主题切换、硬件与系统只读页**：未做
6. **任务栏条**：不支持垂直任务栏；自动隐藏任务栏时回退到屏幕底部条带（会被滑出的任务栏盖住）

**技术债 / 注意点**

- `HistorySnapshot` 目前含 CPU/内存/网络/磁盘/GPU usage；GPU 温度历史已移除，温度仅当前值
- `SettingsPage` 的分区切换依赖 `QListWidget::currentRowChanged`，别改成只改 selection
- 告警只在快照回调里判定（1 Hz 或配置间隔），没有独立线程

---

## 8. 关键文件索引

| 文件 | 作用 |
|---|---|
| `src/core/model/SystemSnapshot.h` | 全部数据模型（含 `GpuInfo`、`Metric<T>`） |
| `src/core/model/HistorySeries.h` / `HistorySnapshot.h` | 历史数据纯模型 |
| `src/core/store/SnapshotStore.{h,cpp}` | 环形缓冲 + 序列提取 |
| `src/core/settings/AppSettings.{h,cpp}` | 设置模型与 QSettings 持久化 |
| `src/core/alerts/TemperatureAlert.{h,cpp}` | 高温告警判定 |
| `src/hardware/NvmlBackend.cpp` | NVML 动态加载、显存、显存温度（field 82） |
| `src/platform/win/GpuProvider.cpp` | 多后端合并、显存优先级、传感器状态 |
| `src/ui/pages/GpuPage.{h,cpp}` | GPU 选择器 + 显存区块 + 使用率曲线 |
| `src/ui/pages/StoragePage.{h,cpp}` | 存储页（含新加的按磁盘选择器） |
| `src/ui/pages/SettingsPage.{h,cpp}` | 设置页五分区 |
| `src/ui/widgets/TaskbarMonitor.{h,cpp}` | 任务栏悬浮条（含全屏回退） |
| `src/ui/widgets/LineChart.{h,cpp}` | 自绘曲线（时间轴、空态、断线） |
| `src/ui/tray/TrayController.{h,cpp}` | 托盘菜单、气泡告警 |
| `src/main.cpp` | 装配点：设置加载、告警、信号连接 |
| `docs/PLAN_*.md` | F2 / 任务栏 / 设置三个功能的设计与结果记录 |

---

## 9. 新会话开场建议

```
1. 读本文件 + AGENTS.md + WORKFLOW_RULES.md
2. git log --oneline -5 / git status 确认分支与未推送提交
3. 若要动代码：先确认授权级别，再 ctest 跑一遍确认基线
4. 继续方向（按用户意愿选）：
   - Intel/AMD GPU 后端（P6/P5）
   - 原 P4：进程显存预算 + 共享内存展示
   - 告警扩展到负载/磁盘/网络
   - 任务栏条细节（字体、显示项、垂直任务栏）
```
