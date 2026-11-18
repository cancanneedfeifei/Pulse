# PLAN_F2：NVIDIA 显存监控

> 阶段：F2（NVIDIA 专用）。**本阶段只做 NVIDIA**，Intel/AMD 显存不纳入。
> 基线提交：`5c81da3`（F1 实时历史曲线）。

---

## 0. 现状调研（F2.1）

| 项 | 现状 | 结论 |
|---|---|---|
| `GpuInfo.vramTotalBytes` | DXGI `DedicatedVideoMemory`（本机 4095 MiB） | 有值，但来自 DXGI，非厂商口径 |
| `GpuInfo.vramUsedBytes` | PDH `GPU Adapter Memory`（设备级专用占用） | 有值，但 PDH 只给"专用"占用 |
| `memoryUsagePercent` | PDH 已用 / DXGI 总量 | 有值 |
| 显存剩余 | **无字段** | 需新增 |
| NVML 显存接口 | **未接入**（仅温度/功耗/风扇/频率/PCI） | 需新增 `nvmlDeviceGetMemoryInfo` |
| 历史曲线 | F1 已有 `HistorySeries` / `HistorySnapshot` / `SnapshotStore`；GPU 只有 usage/temperature | 需扩展 vram 序列 |

**NVML 标准接口**：`nvmlDeviceGetMemoryInfo(nvmlDevice_t, nvmlMemory_t*)`，`nvmlMemory_t { unsigned long long total; unsigned long long free; unsigned long long used; }`，单位字节。

本机实测（`nvidia-smi`）：`4096 MiB total / 145 MiB used / 3951 MiB free`。

判定：**现有字段可复用一部分**（`vramTotalBytes` / `vramUsedBytes` / `memoryUsagePercent`），但需要新增"剩余容量"字段，并把 NVIDIA 场景的数据源从 DXGI/PDH 切换为 NVML（NVML 才是厂商权威口径）。

---

## 1. 数据模型（F2.2）

```cpp
// GpuInfo 新增
Metric<quint64> vramFreeBytes;      // 剩余显存（NVML free；无 NVML 时 total-used 推导，仅当两者都有）

// GpuSensorReading 新增（厂商读数）
std::optional<quint64> memoryTotalBytes;
std::optional<quint64> memoryFreeBytes;
std::optional<quint64> memoryUsedBytes;
```

规则：

1. 所有容量内部统一 **字节**，格式化只在 UI 层。
2. 缺失一律 `Unavailable` + 原因，**不得填 0**。
3. `memoryUsagePercent` 仅在 total>0 时计算：`used / total * 100`。
4. 状态复用 `GpuSensorState`（`memoryStatus`）。

---

## 2. NVML 采集（F2.3）

- 在 `NvmlBackend` 的符号解析表里增加 `nvmlDeviceGetMemoryInfo`（**可选符号**：老驱动缺失时不影响其它指标）。
- `readDevice()` 中读取并写入 `GpuSensorReading` 三个字段，失败则该字段留空。
- 不新增 NVML 初始化/释放逻辑，复用现有多后端注册与 `releaseModule()` 生命周期。
- 采样在采样线程，UI 线程永远不直接调用 NVML。

---

## 3. 设备关联（F2.4）

- 显存数据随 `readSensors(key)` 一起返回，天然绑定当前 `GpuDeviceKey`（P3 的 PCI BDF 匹配）。
- 多 NVIDIA GPU：每块卡各自 `readDevice`，互不串数据；同名多卡仍由 P2 去重保护。
- GPU 页切换设备后，显存数据来自该设备的 `GpuInfo`，不读其它设备。

---

## 4. 历史（F2.5）

- `GpuHistoryEntry` 增加 `HistorySeries vramUsed;`（字节）。
- `SnapshotStore` 增加 `gpuVramUsedHistory(key)`，并在 `historySnapshot()` 中填充。
- 复用 F1 的 300 点环形缓冲与真实时间戳；缺失帧 `nullopt` 断线。
- 不新增任何缓存系统，不触发额外采集。

---

## 5. UI（F2.6 / F2.7 / F2.8）

GPU 详情页在指标瓦片下方新增「显存」区块：

```
显存
4.2 GB / 8.0 GB            52.5% 已用
[████████████░░░░░░░░]      ← BarMeter
剩余 3.8 GB
```

- 数值格式化：`GB` 保留 1 位小数，使用现有 `core::formatBytes` 风格（新增 `formatGigabytes` 或直接用 `splitBytes`）。
- 进度条复用 `BarMeter`（已有控件）。
- 新增「显存历史」曲线（第三张），范围选择器与现有 1/3/5 分钟共用；Y 轴单位 `GB`。
- 曲线跟随 P7 设备选择器；切换只重取内存中的历史。
- 布局：显存区块放在指标瓦片与曲线之间，宽度占满，高度约 120 px；小窗口下页面已有 `QScrollArea`，可滚动。

---

## 6. 文档（F2.9）

- 本文件 `docs/PLAN_F2.md`。
- `docs/ARCHITECTURE.md` 附录 F：NVIDIA 显存数据源与口径。
- `docs/UI_DESIGN.md`：显存区块与曲线规范。
- 明确记录：**Intel / AMD 显存未纳入本阶段**。

---

## 7. 测试（F2.10）

| 用例 | 方式 |
|---|---|
| NVML 显存与 `nvidia-smi` 一致 | 真机：total/used/free 对比，允许 ±1 MiB / 1 帧误差 |
| used + free == total | 真机断言（NVML 口径） |
| 使用率计算 | `used/total*100`，误差 < 0.1 |
| NVML 失败降级 | 符号缺失/调用失败 → 字段 `Unavailable`，其它指标不受影响 |
| 设备切换 | 合成快照两块卡不同显存，切换后页面数值随设备 |
| 历史窗口 | 1/3/5 分钟切片点数正确，缺失帧断线 |
| 页面渲染 | 有值显示 `x GB / y GB` 与百分比；无值显示 `N/A` |
| 回归 | 全量 ctest、Debug/Release 0 warning |

---

## 8. 分步任务

| 步骤 | 内容 |
|---|---|
| F2.2 | 模型与厂商读数结构扩展 |
| F2.3 | NVML 显存符号 + 读取 |
| F2.4 | Provider 合并（NVML 优先，DXGI/PDH 兜底） |
| F2.5 | 历史序列扩展 |
| F2.6 | GPU 页显存区块（文本 + BarMeter） |
| F2.7 | 显存历史曲线 |
| F2.8 | 布局调整 |
| F2.9 | 文档 |
| F2.10 | 全量测试 + 双构建 + 截图 |

---

## 9. 风险

1. 老驱动可能不导出 `nvmlDeviceGetMemoryInfo`（v1 名称）→ 可选符号 + 降级。
2. 半虚拟化/远程桌面下 NVML 显存可能不准 → 以 NVML 为准，文档标注。
3. 显存"使用率"与 `nvidia-smi` 的 `utilization.memory` 不是同一指标（后者是显存带宽利用率），本阶段只做**容量占用率**，不混用。
---

## 10. 执行结果（已实施）

| 项 | 结果 |
|---|---|
| NVML 显存 | ✅ `total=4 GiB / used≈152 MB / free≈3.9 GiB`（与 `nvidia-smi` 一致） |
| 数据模型 | ✅ `vramFreeBytes` 新增；`GpuSensorReading` 增加显存三项 |
| 设备关联 | ✅ 随 `readSensors(GpuDeviceKey)` 返回，PCI BDF 匹配 |
| 历史 | ✅ `HistorySeries vramUsed` + `SnapshotStore::gpuVramUsedHistory()` |
| UI | ✅ 「显存」区块（文本 + BarMeter + 剩余）与「显存历史」曲线 |
| 测试 | ✅ NVML 显存断言、历史序列过滤、页面显示与切换 |
| 范围 | Intel / AMD 显存**未实现**（按计划） |
---

## 11. 显存温度（NVIDIA，已实现）

| 项 | 内容 |
|---|---|
| 接口 | `nvmlDeviceGetFieldValues`（动态加载，可选符号） |
| 字段 | `NVML_FI_DEV_MEMORY_TEMP = 82` |
| ABI | `nvmlFieldValue_t{ fieldId, scopeId, timestamp, latencyUsec, valueType, nvmlReturn, value(union) }`，`static_assert` 校验 size=40 / value offset=32 |
| 解码 | 按 `valueType` 选择 `dVal/uiVal/ulVal/ullVal/sllVal/iVal/usVal` |
| 有效值 | `(0, 150] °C`，越界视为无效 |
| 失败降级 | 符号缺失 / 调用失败 / 字段不支持 / 值类型未知 / 值越界 → `Unavailable` 且带具体原因；不影响核心温度等其它指标 |
| UI | GPU 详情表新增「显存温度」行，不可用显示 `N/A` |
| 本机实测 | `memory temperature unsupported (3)`（NVML_ERROR_NOT_SUPPORTED），与 `nvidia-smi` 的 `Memory Current Temp: N/A` 一致 |