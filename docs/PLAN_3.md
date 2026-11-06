# Phase 3 实施计划：GPU Monitoring

> 依据 `docs/DEVELOPMENT.md §5`。目标：接入 GPU 真实数据，厂商无关能力优先，厂商传感器作为可选后端。

## 数据源分工（已定）

| 数据 | 来源 | 说明 |
|---|---|---|
| 枚举 / 型号 / 厂商 / 显存总量 | DXGI（`IDXGIFactory1`） | 按 LUID 标识设备；过滤软件适配器 |
| 使用率 | PDH `GPU Engine(*)\Utilization Percentage` | 按 LUID 聚合，UI 标注 `PDH GPU ENGINE AGGREGATE` |
| 显存占用 | PDH `GPU Adapter Memory(<luid>)\Dedicated Usage` | 与 `nvidia-smi memory.used` 口径不同 |
| 温度/功耗/风扇/频率 | NVML（`LoadLibraryW`） | 仅 NVIDIA；不随包分发、无链接期依赖 |

## 聚合语义（已用单测锁定）

1. 同一引擎类型下跨进程求和；
2. 不同引擎类型之间取最大值（3D 与 Copy 可同时跑满，相加会得到 120% 的假数据）；
3. 结果封顶 100；
4. 该 LUID 无样本 → `N/A`，不是 0%。

## 任务

| # | 内容 | 状态 |
|---|---|---|
| T1 | DXGI 枚举（`GpuEnumerator`） | ✅ 实测 2 卡 + LUID 正确 |
| T2 | PDH 使用率聚合 + 显存（`GpuEngineAggregator` / `GpuPdhSource`） | ✅ 与 nvidia-smi 交叉验证一致 |
| T3 | NVML 可选后端（`pulse_hardware/NvmlBackend`） | ✅ 53 °C / 7.10 W，风扇不支持→N/A |
| T4 | `GpuProvider` 组装 + UI 多卡列表 | ✅ Overview GPU 卡 + GPU 页 |
| T5 | 文档与验收 | ✅ 本文 + ARCHITECTURE + DEVELOPMENT |

## 已知口径差异

- PDH `Dedicated Usage`（实测 44 MB）≠ `nvidia-smi memory.used`（145 MiB）：后者含驱动侧额外占用。
- PDH 使用率是**引擎聚合**，与厂商原生利用率不保证逐点相同。