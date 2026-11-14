# Phase 5 实施计划：Power Monitoring

> 依据 `docs/DEVELOPMENT.md §7`。本文件为**调研与规划**，不含业务代码。
> 本机：Windows 10/11 x64、**非管理员**、笔记本（i5-11260H + 内置电池）。

## 0. 前置事实（本机实测，非管理员）

| 探测 | 结果 |
|---|---|
| `GetSystemPowerStatus` | `ACLineStatus=1`（接电源）、`BatteryFlag=1`（充电中/已满）、`BatteryLifePercent=100`、`BatteryLifeTime=-1`、`BatteryFullLifeTime=-1` |
| `Win32_Battery` | `Status=OK`、`EstimatedChargeRemaining=100`、`EstimatedRunTime=71582788`（哨兵值，实际未知）、`BatteryStatus=2`（AC 在线）、`Chemistry=6`（锂离子）、`DesignVoltage=14882 mV` |
| `root/WMI BatteryStatus` | `RemainingCapacity=38602`、`Voltage=14882`、`ChargeRate=0`、`DischargeRate=0`、`Charging=False`、`PowerOnline=True`；**`DesignedCapacity` 与 `FullChargedCapacity` 为空** |
| PnP | `ACPI\PNP0C0A`（控制方法电池）+ `ACPI0003`（AC 适配器） |

**结论**
1. 电量百分比、AC/电池状态、是否充电：**普通权限可读且可靠**（`GetSystemPowerStatus`）。
2. 剩余时间：本机在 AC 下返回 `-1`（未知）→ 按规则 `N/A`。
3. **电池健康（设计容量 / 满充容量）**：本机 ACPI WMI **未提供**；需尝试 `IOCTL_BATTERY_QUERY_INFORMATION`，仍失败则 `N/A`。
4. 电池功率 / 充放电速率：本机为 0 或不可用 → `N/A`（不推算）。

---

## 1. 页面最终功能清单

| 指标 | 来源 | 本机状态 |
|---|---|---|
| 电池是否存在 | `GetSystemPowerStatus`（`BatteryFlag=128` 表示无电池） | ✅ 有电池 |
| 当前电源 | AC / Battery | ✅ AC |
| 电量百分比 | `GetSystemPowerStatus.BatteryLifePercent` | ✅ 100% |
| 充电状态 | `ACLineStatus` + `BatteryFlag`（充电中 / 放电 / 已满 / 未充电） | ✅ 已满（AC） |
| 剩余时间 | `BatteryLifeTime`（秒，`-1`=未知） | ✅ N/A（AC 下未知） |
| 电池功率 | `IOCTL_BATTERY_QUERY_INFORMATION`（`BATTERY_INFORMATION`/状态） | ⏳ 待验证 |
| 电池健康 | `DesignedCapacity` / `FullChargedCapacity`（IOCTL 优先，WMI 回退） | ⏳ 本机 ACPI WMI 为空 |

不做：电池循环次数、温度、厂商电池管理（ThinkPad/Dell 专有接口）。

---

## 2. 数据源对比

| 指标 | 方案 A | 方案 B | 结论 |
|---|---|---|---|
| 电量 / AC / 充电 | `GetSystemPowerStatus`（kernel32，无依赖） | `Win32_Battery`（WMI） | **A**：更快、无线程阻塞风险 |
| 剩余时间 | `BatteryLifeTime` | `EstimatedRunTime` | A；两者都需要过滤 `-1` 与 `71582788` 哨兵 |
| 健康（容量比） | `IOCTL_BATTERY_QUERY_INFORMATION`（`BatteryInformation`） | `root/WMI BatteryStatus` | **A 优先，B 回退**；都取不到 → `N/A` |
| 功率 | `BATTERY_STATUS.Rate`（mW） | 电压 × 电流推算 | 只用 A；不推算 |

---

## 3. 数据契约

现有 `PowerInfo` 已覆盖大部分字段（`isBatteryPresent` / `isOnAcPower` / `chargeState` / `batteryPercent` / `secondsRemaining` / `batteryPowerW` / `batteryHealthPercent`），Phase 5 **不新增字段**。

`ChargeState` 映射：

| 条件 | `chargeState` |
|---|---|
| 无电池（`BatteryFlag == 128`） | `Unknown`（且 `isBatteryPresent = false`） |
| `ACLineStatus == 1` 且 `BatteryFlag & 8`（充电中） | `Charging` |
| `ACLineStatus == 1` 且电量 100% 且未充电 | `Full` |
| `ACLineStatus == 1` 且不充电 | `NotCharging` |
| `ACLineStatus == 0` | `Discharging` |

规则：
- 百分比无效（`255`）→ `N/A`，不显示 0。
- 剩余时间 `-1` / `71582788` → `N/A`。
- 健康比 = `FullChargedCapacity / DesignedCapacity`；任一为 0 或缺失 → `N/A`。
- 功率只在 `Rate` 有效且非 0 时给出；放电为正、充电为负的符号约定需在编码时固定并写注释。

---

## 4. 架构

```text
core/provider/IPowerProvider.h
        ▲
platform/win/PowerProvider.{h,cpp}
   ├─ GetSystemPowerStatus（1 s 级，无阻塞）
   └─ IOCTL_BATTERY_QUERY_INFORMATION（容量/率，节流 30 s）
```

- 装配在 `app`，注入 `SamplerWorker`，与现有 provider 同构。
- 电池 IOCTL 属于"慢速"边缘：单次 < 5 ms 时可留在主采样线程；实测超 50 ms 才拆慢速通道。
- `PowerProvider` 在 `initialize()` 里探测电池是否存在，无电池时 `isBatteryPresent = false` 并直接返回，不反复尝试 IOCTL。

---

## 5. 采样周期

| 数据 | 周期 |
|---|---|
| AC/电量/充电状态 | 1 s（与现有采样一致） |
| 剩余时间 | 1 s（跟随 `GetSystemPowerStatus`） |
| 容量/健康 | 30 s（IOCTL 节流；`Stale` + 时间戳） |
| 功率 | 30 s（同健康，若来自同一 IOCTL） |

---

## 6. UI 变更

| 位置 | 现状 | Phase 5 |
|---|---|---|
| Overview POWER 卡 | `N/A`（未采集） | 电量百分比为主值；次行 AC/充电状态；无电池时显示 `N/A` + "No battery"（此时是**实测结论**，非假设） |
| POWER 页 | 4 个指标全部 `N/A` | 电量 / 状态 / 剩余时间 / 健康；明细表：AC 在线、充电状态、设计容量、满充容量、电压 |

Stale 标记沿用 `MetricTile` 小圆点（健康/功率可能是 30 s 节流）。

---

## 7. 测试计划

**单元测试（纯函数）**
- `BatteryFlag` / `ACLineStatus` → `ChargeState` 映射（含无电池、未知 `255`、哨兵 `71582788`）。
- 剩余时间过滤：`-1`、`0`、`71582788` → `N/A`；正常值保留。
- 健康比计算：正常、分母为 0、分子 > 分母（数据异常）→ 处理规则。
- 功率符号约定。

**真机验证**
- 本机（AC + 100%）：电量 100%、状态 Full、剩余时间 `N/A`、健康 `N/A`（若 IOCTL 也取不到）。
- 拔掉电源后：状态变 Discharging，剩余时间出现具体值（若系统提供）。

**验收标准**
1. 电量与 AC 状态正确，非管理员。
2. 无电池时（台式机）显示 `N/A` + "No battery"，不崩溃。
3. 健康/功率不可读时 `N/A` 且有原因，不推算。
4. Debug / Release 0 warning，`ctest` 全绿。

---

## 8. 任务分解

| # | 内容 | 验收 |
|---|---|---|
| T1 | `IPowerProvider` + `PowerProvider`（`GetSystemPowerStatus`）+ 纯函数解析 + 单测 | 本机电量/状态有值 |
| T2 | `IOCTL_BATTERY_QUERY_INFORMATION`（容量/健康/功率）+ 节流 + `Stale` | 本机若取不到则 `N/A` + 原因 |
| T3 | 装配（SamplerWorker / MonitorService / main）+ UI（Overview 卡、POWER 页） | 真机截图 |
| T4 | 文档（ARCHITECTURE 附录 D、DEVELOPMENT §7、AGENTS 状态）+ 收尾 | 双构建 0 warning、`ctest` 全绿 |

---

## 9. 待确认

1. **剩余时间在 AC 下**：本机返回未知。是否接受 `N/A`，还是希望显示"接电源中"作为文本？
2. **功率符号**：放电为正 / 充电为负（Windows 惯例），确认采用？
3. **无电池设备**（台式机）POWER 卡是显示 `N/A + No battery`，还是整卡置灰？建议前者（保持卡片高度不变）。
---

## 10. 执行状态（已实现）

| 内容 | 结果 |
|---|---|
| `IPowerProvider` / `PowerProvider` | ✅ `GetSystemPowerStatus` + Battery Class Driver IOCTL |
| 设备枚举 | ✅ `SetupDiGetClassDevs(GUID_DEVINTERFACE_BATTERY)`，多电池逐个处理 |
| BatteryTag | ✅ 独立维护；`ERROR_FILE_NOT_FOUND` / `ERROR_INVALID_PARAMETER` 时重取一次，不无限重试 |
| 容量 / 健康 | ✅ `IOCTL_BATTERY_QUERY_INFORMATION`；30 s 节流；多电池加权 `ΣFull/ΣDesigned` |
| 实时状态 | ✅ `IOCTL_BATTERY_QUERY_STATUS`，位标志判读（`0x01`=AC ≠ 放电） |
| 功率符号 | ✅ 采集层 `normalizeRateMw = -rawRate`（放电为正），保留 `rawRateMW` 供诊断 |
| 剩余时间 | ✅ AC 供电 → `Unavailable("on AC power")`，UI 显示 `—` |
| Stale | ✅ 容量数据节流帧标 `Stale` + 真实采样时间 |
| UI | ✅ POWER 页（电量/状态/剩余/健康 + 明细表）、Overview POWER 卡 |

本机实测（非管理员）：Designed 40150 mWh、FullCharged 38602 mWh、Cycle 0、健康度 **96.1%**、电压 14.865 V、AC 供电、剩余时间 `—`。

**未实机验证**：放电状态下的功率符号与剩余时间（本机探测时一直插电）；多电池设备（本机仅 1 块）；台式机无电池路径（仅代码分支覆盖）。
---

## 11. T3 缺陷修复与验收（Phase 5 关闭）

关闭审查发现 3 个问题，T3 已修复：

| 编号 | 问题 | 修复 |
|---|---|---|
| D1 | 容量/电压被 `powerCount > 0` 门控，`BATTERY_UNKNOWN_RATE` 时误判 N/A | 门控改为 `anyStatus`，功率独立判断 |
| D2 | 节流与查询失败共用 `Throttled` 提示、失败每秒重试 | 引入纯函数状态机（`isInfoQueryDue`/`recordInfo*`/`infoOutcome`），区分 `Throttled` 与 `QueryFailed (code)`，失败后 30 s 内不重试，`lastSuccessMs` 独立维护 |
| D3 | 重复 `initialize()` 未释放旧句柄 | clear 前逐个 `CloseHandle` |

测试：`tst_battery_parsing` 16 个用例（含节流窗口、首次失败、失败保留旧值、失败后不重试、超时重试、Stale 时间来源）、`tst_power_provider` 6 个用例（含重复初始化）；全仓 21 套件全绿，双构建 0 warning。

**仍未验证（无硬件条件）**：放电时的功率符号与剩余时间、多电池聚合、无电池设备。以上仅为代码分支 + 单元测试覆盖，不等于实机验证。

记录但未修复：D4（多电池 `PowerState` 按位或聚合启发式）、D5（健康度 >100% 缺少显式异常标记）。