# Phase 2 实施计划：CPU & Memory Monitoring

> 依据 `docs/DEVELOPMENT.md §4`。阶段目标：打通"采集 → 快照 → 缓存 → 页面"的真实数据链路，先覆盖 CPU 与 Memory。
> 本阶段结束后，界面上的 `DEMO` 数据必须全部删除。

---

## 0. 边界

**做**
- `pulse_core`：Provider 接口、`SnapshotStore`（有界环形缓存 300 点）、单位格式化。
- `pulse_platform`：CPU（PDH + 注册表 + 拓扑）、Memory（`GlobalMemoryStatusEx`）。
- `app`：`MonitorService`（采样线程 + 1 s 定时）。
- UI 接线：Overview 的 CPU/Memory 卡片、CPU 页、MEMORY 页、历史曲线、五态。
- 删除 `src/app/DemoSnapshot.*` 与 TopBar 的 `DEMO` 徽标。

**不做**
- GPU / Storage / Network / Power 的真实采集（保持 `Unavailable`，UI 显示 `N/A`）。
- CPU 核心温度（无通用可靠用户态来源；仅 ACPI 热区可读，语义不同）。
- 任何数据库、网络、提权。

---

## 1. 架构落地

```text
pulse_platform::CpuProvider ─┐
pulse_platform::MemoryProvider ─┤
                                ├─→ MonitorService(QThread) ─→ SystemSnapshot
                                │                                │
                                │                                ▼
                                └────────────────────→ SnapshotStore(300 点环形)
                                                                 │  snapshotAppended
                                                                 ▼
                                                        MainWindow::setSnapshot
```

| 目标 | 现状 | 目标状态 |
|---|---|---|
| `pulse_core` | INTERFACE（只有头） | **STATIC**（新增 store / format / 接口实现） |
| `pulse_platform` | 不存在 | **新建 STATIC**，仅链接 `pulse_core` + Qt6::Core |
| `pulse_ui` | 依赖 `pulse_core` | 不变（**不得**依赖 platform） |
| `app` | `main.cpp` + DemoSnapshot | 增加 `MonitorService`，装配 provider |

依赖方向严格遵守 AGENTS §4.2：`ui` 不认识 `platform`，只认 `core` 的数据模型。

---

## 2. 数据口径（关键决定）

| 指标 | 来源 | 说明 |
|---|---|---|
| CPU 使用率 | PDH `\Processor Information(_Total)\% Processor Utility` | 与任务管理器同源；**丢弃第一次采样**（PDH 首采为 0） |
| CPU 频率 | PDH `% Processor Performance` × 注册表 `~MHz` 基准 | 反映睿频，不是固定 TDP 频率 |
| CPU 型号 | 注册表 `HKLM\HARDWARE\DESCRIPTION\System\CentralProcessor\0\ProcessorNameString` | 失败 → `Unavailable` |
| 核心/线程数 | `GetLogicalProcessorInformationEx(RelationProcessorCore)` + 逻辑处理器计数 | 失败 → `Unavailable` |
| CPU 温度 | PDH `\Thermal Zone Information(\_TZ.TZ0)\High Precision Temperature`（0.1 K） | **ACPI 热区语义**，非核心温度；UI 标注来源；计数器缺失/采样失败/越界 → `Unavailable` |
| 内存总量/可用 | `GlobalMemoryStatusEx` | 已用 = `ullTotalPhys - ullAvailPhys`（与任务管理器一致） |
| 内存使用率 | 已用 / 总量 | 派生值，不单独采集 |

- 采样周期默认 **1000 ms**，可从 Settings 的 500/1000/2000/5000 切换。
- 历史缓存 **300 点**（1 s 周期 = 5 分钟）。
- 任何采集失败：`Metric::unavailable(原因)`，`status = Unavailable` 或 `Error`，**绝不填 0**。

---

## 3. 任务分解

每个 Task 都以「编译通过 + 测试通过 + 独立提交」结束，等价于 PLAN_1B 的粒度。

| # | 内容 | 产出 | 测试 |
|---|---|---|---|
| **T1** | core 契约与存储 | `provider/ICpuProvider.h`、`provider/IMemoryProvider.h`、`store/SnapshotStore.{h,cpp}`、`format/UnitFormat.{h,cpp}`；`pulse_core` 转 STATIC | `tst_store`（环形覆盖/顺序/空态/序列提取）、`tst_format`（字节/速率/频率） |
| **T2** | CPU provider | `platform/win/CpuProvider.{h,cpp}`、`platform/win/PdhQuery.{h,cpp}` | `tst_platform_smoke`（值域 0–100、核心数 > 0、型号非空） |
| **T3** | Memory provider | `platform/win/MemoryProvider.{h,cpp}` | 同上（总量 > 0、可用 ≤ 总量、比率 0–100） |
| **T4** | 采样服务 | `app/MonitorService.{h,cpp}`（QThread + worker + 1 s 定时 + 优雅停止） | `tst_monitor_service`（用 fake provider 验证周期与停止） |
| **T5** | UI 接线 | Overview/Cpu/Memory 页接 `SnapshotStore`；曲线接历史；五态生效 | 现有 `tst_pages` 扩展断言 |
| **T6** | 移除 DEMO + 验收 | 删除 `DemoSnapshot.*`、`DEMO` 徽标、`demoNetworkSeries()` | 手动对照任务管理器 + 长跑记录 |

---

## 4. 测试策略

- **纯函数**（格式化、环形缓存）→ 单测覆盖边界。
- **provider** → 契约测试：只断言值域与状态，不断言具体数值（机器间会变）。
- **线程** → 用 fake provider + 短周期验证"按周期产出 / 停止不卡死"。
- **手动验收** → 与任务管理器并排截图，记录差异与解释。

---

## 5. 风险与对策

| 风险 | 对策 |
|---|---|
| PDH 计数器名本地化 | 只用 `PdhAddEnglishCounterW` |
| 首次采样为 0，曲线跳变 | 丢弃第一个样本，`status = Loading` |
| `% Processor Utility` 不存在（旧系统） | 回退到 `\Processor(_Total)\% Processor Time`，并在 `detail` 标注口径 |
| 注册表读不到型号 | `Unavailable`，不猜型号 |
| UI 线程被阻塞 | 采集只在线程内，UI 仅收 `QueuedConnection` 信号 |
| 长跑内存增长 | 环形缓存固定 300，测试断言容量不变 |

---

## 6. 验收（对应 DEVELOPMENT §4）

1. CPU 使用率与任务管理器同量级，差异能解释（口径：Utility vs Time）。
2. Memory 与"任务管理器 → 性能 → 内存"一致（±1%）。
3. 1 s 刷新稳定，UI 无卡顿（拖动窗口不冻结）。
4. 采集失败（模拟 provider 返回 unavailable）→ 页面显示 `N/A`，无 0、无崩溃。
5. 运行 10 分钟，进程内存无持续增长（环形缓存有界）。
6. Debug / Release 双构建 0 warning，`ctest` 全绿。
---

## 7. 执行状态（2026-11-06）

| Task | 结果 |
|---|---|
| T1 | ✅ pulse_core 升为 STATIC；provider 契约、SnapshotStore、UnitFormat；	st_store 6 例、	st_format 4 例 |
| T2 | ✅ pulse_platform + PdhQuery + CpuProvider；实测 i5-11260H 6C/12T、使用率 11%、频率 3879 MHz，WMI 同源交叉验证一致 |
| T3 | ✅ MemoryProvider；实测 15.8 GB / 已用 8.8 GB / 56%，与 WMI 一致 |
| T4 | ✅ SamplerWorker + MonitorService（QThread、QueuedConnection、优雅停止）；	st_monitor_service 4 例 |
| T5 | ✅ Overview / CPU / MEMORY 接真实快照与历史曲线；五态生效；DEMO 徽标与 DemoSnapshot 已删除 |
| T6 | ⬜ 长跑与对照验收（需人工确认） |

补充决定：Overview 的 CPU 卡主值固定为使用率，ACPI 热区温度只作为次行文本 `ACPI zone NN °C` 出现（语义不等于 CPU 温度）；GPU/电源卡显示 N/A 与"not collected in phase 2"，不再输出"无电池"这类未经采集的结论。