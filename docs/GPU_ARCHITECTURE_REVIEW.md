# GPU 多厂商统一采集架构：审查与规划

> 状态：**规划文档（未实施）**。本文只做代码审查、技术调研与架构设计，不含任何业务代码改动。
> 审查对象：`src/core/provider/IGpuProvider.h`、`src/platform/win/Gpu{Enumerator,PdhSource,EngineAggregator,Provider}.*`、`src/hardware/NvmlBackend.*`、`src/ui/pages/GpuPage.cpp`、`OverviewPage.cpp`、`src/platform/CMakeLists.txt`。
> 本机实测环境：Windows 10 22H2 (19045.6466)、Intel UHD Graphics（0x8086:0x9A68）+ NVIDIA RTX 3050 Laptop（0x10DE:0x25A2），双显卡笔记本。

---

## 1. 当前 GPU 架构现状

### 1.1 分层与数据流

```
GpuEnumerator (DXGI)  ──┐
GpuPdhSource   (PDH)  ──┼─► GpuProvider (platform) ──► GpuInfo[] ──► SystemSnapshot
NvmlBackend    (NVML) ──┘        ▲                        │
                                 │                        ▼
                        IGpuSensorBackend            GpuPage / OverviewPage
```

| 组件 | 文件 | 职责 |
|---|---|---|
| 枚举 | `GpuEnumerator.cpp` (70 行) | `CreateDXGIFactory1` + `EnumAdapters1` + `DXGI_ADAPTER_DESC1`，过滤 `DXGI_ADAPTER_FLAG_SOFTWARE` |
| 使用率 | `GpuPdhSource.cpp` (148 行) | PDH `\GPU Engine(*)\Utilization Percentage`，按 LUID 前缀匹配，`GpuEngineAggregator` 按引擎类型求和后取最大 |
| 显存 | 同上 | PDH `\GPU Adapter Memory(*)\Dedicated Usage` |
| 厂商传感器 | `NvmlBackend.cpp` (190 行) | `LoadLibraryW("nvml.dll")` + 7 个 `GetProcAddress`，按**设备名**匹配 |
| 聚合 | `GpuProvider.cpp` (155 行) | 合并通用数据与厂商读数，写入 `GpuInfo` |
| 契约 | `IGpuProvider.h` (43 行) | `IGpuProvider`（对外）+ `IGpuSensorBackend`（厂商后端） |
| UI | `GpuPage.cpp` (111 行) | 取 `isPrimary`，无则取 `gpus.front()`；下方列表遍历全部 GPU |

### 1.2 本机 DXGI 实测（`D:\PulseProbe\dxgi_probe.exe`，只读）

```
[0] Intel(R) UHD Graphics            0x8086:0x9A68  Dedicated 128 MB  Shared 8081 MB  LUID 0x0:0x122CF
[1] NVIDIA GeForce RTX 3050 Laptop   0x10DE:0x25A2  Dedicated 3991 MB Shared 8081 MB  LUID 0x0:0x17512
[2] Microsoft Basic Render Driver    0x1414:0x008C  Dedicated 0 MB                      (SOFTWARE，已被过滤)
```

PDH 实例名（小写 LUID，代码已按大小写不敏感匹配）：

```
luid_0x00000000_0x000122cf_phys_0     ← Intel 核显
luid_0x00000000_0x00017512_phys_0     ← NVIDIA 独显
pid_1040_luid_0x..._eng_0_engtype_3d  ← 进程级引擎实例
```

**结论：双显卡枚举与 LUID 映射是通的，这是现有架构最有价值的部分。**

---

## 2. 现有架构存在的问题

| # | 问题 | 位置 | 影响 |
|---|---|---|---|
| P1 | **厂商后端只有一个槽位**，且只在 `app` 里构造 NVML 实例 | `main.cpp`、`GpuProvider::Impl::backend` | 加 AMD/Intel 必须改 `GpuProvider`，无法并列 |
| P2 | **主卡判定写死厂商字符串**：`vendor == "NVIDIA" \|\| "AMD"` | `GpuProvider.cpp:146` | Intel Arc 独显永远选不中；纯 Intel 机器取第一块（核显），可接受但语义不对 |
| P3 | **无"类型"概念**：模型没有 `Integrated/Discrete` | `SystemSnapshot.h` `GpuInfo` | 核显 128 MB "专用显存"会被当作真实 VRAM 展示；无法据此调整展示 |
| P4 | **NVML 按设备名匹配**，靠 `normalizeDeviceName()` 去 `nvidia ` 前缀 | `NvmlBackend.cpp:138-160` | 多卡同名、驱动改名、OEM 后缀都会错配；应改为 PCI ID/LUID 匹配 |
| P5 | **能力状态不可表达**：`Unsupported` 与 `Unavailable` 都落到 `detail` 字符串 | `GpuProvider.cpp:129-137` | UI 无法区分"这卡没有传感器"和"这次读失败"；统计/诊断困难 |
| P6 | **无共享内存 / 显存温度字段** | `GpuInfo` | 核显只能显示 128 MB VRAM 或 N/A，用户看不到"共享 8 GB"这件事 |
| P7 | **没有时钟回退**：无 NVML 时核心/显存频率一律 N/A | `GpuProvider.cpp:128-137` | Intel/AMD 用户缺失一整块信息，其实 PDH 有部分可用计数器 |
| P8 | **失败隔离只到"单卡"**：厂商读数一次失败，该卡 5 个字段全 N/A | 同上 | 单项失败不应该连坐其它项（如只有风扇不支持） |
| P9 | **UI 与主卡策略耦合**：页面自己找 `isPrimary` 再回退 `front()` | `GpuPage.cpp:71`、`OverviewPage.cpp:96` | 多卡机器用户无法切换查看第二块 GPU |
| P10 | **进程级数据未使用**：`IDXGIAdapter3::QueryVideoMemoryInfo` 完全没调用 | — | 这是 Windows 唯一能给出"预算/占用"的官方接口，缺失后无法表达显存压力 |

> 说明：P1–P10 都是**扩展性问题**，不是当前 bug。现有代码在 NVIDIA 单卡/双卡本机工作正常。

---

## 3. NVIDIA / AMD / Intel 技术方案对比

| 维度 | NVIDIA (NVML) | NVIDIA (NVAPI) | AMD (ADLX) | AMD (ADL) | Intel (IGCL / PDH) |
|---|---|---|---|---|---|
| 形态 | `nvml.dll`（驱动自带） | `nvapi64.dll`（驱动自带） | `adlx*.dll`（Adrenalin 自带） | `atiadlxx.dll`（旧） | IGCL DLL（驱动自带）；PDH 为系统通用 |
| 获取方式 | 运行时 `LoadLibrary` | 运行时 `LoadLibrary` | 运行时 `LoadLibrary` | 运行时 `LoadLibrary` | 同上 |
| 需管理员 | 否（多数遥测） | 否 | 否 | 否 | 否 |
| 需额外安装 | 否（装驱动即有） | 否 | 否（需较新驱动支持 ADLX） | 否 | 否 |
| 温度 / 功率 / 频率 | ✅ 完整 | ✅ 完整 | ✅ 完整 | ✅（旧） | 温度：部分；功率：部分；频率：有限 |
| 显存温度 | ⚠️ 仅部分型号（`NVML_FI_DEV_TEMPERATURE_MEM`） | ⚠️ 同上 | ⚠️ 部分 | ❌ | ❌ |
| 稳定性 | 高（官方支持） | 高 | 中（版本与驱动强绑定） | 低（已停止演进） | 中（公开资料少，需实测） |
| 许可证 | NVIDIA 驱动 EULA，允许调用 | 同左 | GPUOpen 许可，**分发条款需确认** | 同左 | 需确认 |
| 现状 | 已接入 | 未接入（不必要） | 未接入 | 不建议 | 未接入 |

**取舍建议**

1. NVIDIA：保留 NVML，**不引入 NVAPI**（功能重叠，多一份 NDA 风险）。
2. AMD：目标 ADLX，ADL 仅作为老卡兜底（可选，不列入首期）。
3. Intel：先看 PDH 能拿到什么，IGCL 作为后续增强；**不能假设 Arc 与 UHD 能力相同**（Arc 有独立显存和温度传感器，UHD 只有共享内存）。

> 表中标注"需确认/需实测"的项，本次没有对应硬件，未做验证，实施前必须补测。

---

## 4. Windows 通用接口的能力边界

| 指标 | DXGI `ADAPTER_DESC1` | DXGI `QueryVideoMemoryInfo` | PDH `GPU Engine` | PDH `GPU Adapter Memory` |
|---|---|---|---|---|
| 设备名 / VendorId / DeviceId | ✅ | — | — | — |
| 专用显存容量 | ✅ 静态 | — | — | — |
| 共享系统内存上限 | ✅ 静态 | — | — | — |
| 设备级显存占用 | ❌ | ❌（**进程级**） | ❌ | ✅ `Dedicated Usage` |
| 显存预算 / 压力 | ❌ | ✅ 但**仅本进程** | ❌ | ❌ |
| 引擎使用率 | ❌ | ❌ | ✅ 按 LUID + 引擎类型 | ❌ |
| 温度 / 功率 / 频率 | ❌ | ❌ | ❌ | ❌ |

**必须区分的三件事**

1. `QueryVideoMemoryInfo` 返回的是**当前进程的预算与占用**，不是整卡占用。拿它当"显卡显存使用率"是错的。
2. `Dedicated Usage` 是**设备级**（全系统）专用显存占用，可以用于"显存已用"。
3. 核显的 128 MB `DedicatedVideoMemory` 是**BIOS 预留**，不是可扩展的显存；真正的"显存"是 `SharedSystemMemory`（本机 8081 MB）。UI 必须同时展示两者，且不能把共享内存叫作"专用显存"。

---

## 5. 多 GPU 统一架构设计

### 5.1 结构（在现有分层上扩展，不重写）

```
core/
  GpuInfo（扩展，见 §6）
  IGpuProvider            ← 对外唯一入口（保留）
  IGpuVendorBackend       ← 新增：厂商后端契约（替代 IGpuSensorBackend）
      vendorId()          → 0x10DE / 0x1002 / 0x8086
      initialize(error)
      read(deviceKey, GpuVendorReading*)
platform/
  GpuProvider             ← 改为：通用数据 + 遍历所有已注册后端按指标合并
  GpuEnumerator / GpuPdhSource（基本不变）
hardware/
  NvmlBackend   : IGpuVendorBackend (NVIDIA)
  AdlxBackend   : IGpuVendorBackend (AMD)     ← 未来
  IgclBackend   : IGpuVendorBackend (Intel)   ← 未来
app/
  main.cpp 组装：vector<unique_ptr<IGpuVendorBackend>> 传给 GpuProvider
```

**关键点：不引入插件系统、不做动态发现。** 后端列表在 `main.cpp` 静态构造，编译期确定；某个后端 `initialize()` 失败即从列表移除，其余照常工作（现有 NVML 已是这个模式，只是槽位只有一个）。

### 5.2 合并规则（避免重复采集）

每块 GPU 的每个指标按固定优先级取值，**只采一次**：

| 指标 | 优先级 1 | 优先级 2 | 兜底 |
|---|---|---|---|
| 名称 / VendorId / DeviceId / 专用显存 / 共享上限 | DXGI | — | 设备不显示 |
| 引擎使用率 | PDH `GPU Engine` | — | `N/A` |
| 专用显存已用 | PDH `GPU Adapter Memory` | — | `N/A` |
| 温度 / 功率 / 风扇 / 核心频率 / 显存频率 | 厂商后端（按 VendorId 匹配） | PDH 可用计数器（Intel 场景） | `N/A` + 原因 |
| 显存温度 | 厂商后端 | — | `N/A` |
| 进程显存预算（可选展示） | `QueryVideoMemoryInfo` | — | `N/A` |

规则细节：

1. 厂商后端**只补通用层拿不到的指标**，不覆盖 PDH 的使用率/显存占用（同一指标只有一个来源，杜绝重复采集）。
2. 厂商后端按 **VendorId + 设备键**匹配，匹配不上就跳过该卡，不影响其它卡。
3. 每个 `Metric` 的 `detail` 记录来源（如 `NVML`、`PDH GPU Engine`），UI tooltip 可直接展示。
4. 后端单指标失败只影响该指标（`GpuVendorReading` 每字段独立 `optional`），不连坐。

---

## 6. 统一数据模型设计

在现有 `GpuInfo` 上**扩展字段**（不破坏既有消费方）：

```cpp
enum class GpuType { Unknown, Integrated, Discrete };

struct GpuInfo {
    // 身份
    QString name;
    QString vendor;              // 显示用："NVIDIA" / "AMD" / "Intel"
    quint16 vendorId = 0;        // 新增：0x10DE / 0x1002 / 0x8086
    quint16 deviceId = 0;        // 新增
    quint32 subsystemId = 0;     // 新增（区分同型号不同 OEM）
    GpuType type = GpuType::Unknown;  // 新增
    quint32 luidLow = 0;         // 新增：与 PDH 对齐
    qint32  luidHigh = 0;
    bool isPrimary = false;

    // 指标（Metric<T> 自带 status/detail）
    Metric<double>  usagePercent;
    Metric<double>  temperatureC;
    Metric<double>  memoryTemperatureC;   // 新增
    Metric<double>  powerW;
    Metric<double>  coreClockMHz;
    Metric<double>  memoryClockMHz;
    Metric<double>  fanPercent;

    Metric<quint64> vramTotalBytes;       // 专用显存（核显为 BIOS 预留，可能很小）
    Metric<quint64> vramUsedBytes;        // 设备级专用已用
    Metric<quint64> sharedMemoryLimitBytes;  // 新增：SharedSystemMemory
    Metric<quint64> sharedMemoryUsedBytes;   // 新增：预算内已用（若可得）
};
```

**状态语义**（继续复用 `Metric<T>` 五态，不新增枚举）：

| 场景 | 表达 |
|---|---|
| 支持且读到 | `Available` + `detail` = 来源 |
| 硬件/接口不支持 | `Unavailable` + `detail` = `"not supported by <source>"` |
| 暂时读不到（首次未采样/设备忙） | `Loading` 或 `Unavailable` + `detail` = `"first sample"` |
| 权限不足 | `Unavailable` + `detail` = `"PermissionDenied (5)"` |
| 读取失败 | `Error` + `detail` = 错误码 |

约束：

- **禁止**用 0 表示不支持（`vramTotalBytes = available(0)` 是错误）。
- 核显的 `vramTotalBytes` 若为 128 MB，必须在 UI 旁标注"预留"，或改用 `sharedMemoryLimitBytes` 作为主显存展示。
- `isPrimary` 的判定改为：**有独显选独显（按 DXGI 枚举顺序），否则选核显**；Intel Arc 也走"独显"分支（依据 `GpuType`，不再看厂商字符串）。

---

## 7. Provider 注册、优先级与回退

### 7.1 注册

```cpp
// app/main.cpp
std::vector<std::unique_ptr<core::IGpuVendorBackend>> backends;
backends.push_back(std::make_unique<hardware::NvmlBackend>());
// 未来：AdlxBackend / IgclBackend
auto gpuProvider = std::make_unique<platform::GpuProvider>(std::move(backends));
```

- 无插件、无注册表、无自动扫描 DLL（避免被 DLL 劫持）。
- 每个后端 `initialize()` 失败 → 记录原因并移除，`GpuProvider` 继续用通用数据工作（**现状已如此**，只是要支持多个）。

### 7.2 优先级与回退

```
指标 → 通用层（DXGI/PDH）──不满足──► 厂商后端（按 VendorId）──不满足──► N/A + 原因
```

回退只在"通用层明确不可用"时发生，**不做数值融合**（例如不能用 PDH 使用率去补厂商功率）。

### 7.3 多 GPU

- 每个 adapter 独立构造 `GpuInfo`，独立合并、独立失败。
- 后端匹配不到某卡 → 该卡仅缺失厂商指标，其余正常。
- 设备热插拔/驱动重置导致 PDH 实例消失 → 该卡本帧 `Unavailable`，下一帧自动恢复（PDH 采集已有此行为）。

---

## 8. PawnIO 是否有必要

**结论：不需要，且不应成为依赖。**

| 需求 | 是否有用户态方案 | 是否需要内核驱动 |
|---|---|---|
| GPU 使用率 / 显存 | PDH + DXGI | ❌ |
| GPU 温度 / 功率 / 频率 | NVML / ADLX / IGCL | ❌ |
| GPU 显存温度 | 厂商 API（部分型号） | ❌ |
| CPU 核心温度 / 风扇转速 / 主板电压 | 无可靠通用方案 | ✅ 需要（PawnIO 一类） |

PawnIO 解决的是 **CPU MSR / Super I/O** 访问，与 GPU 遥测无关。GPU 侧所有目标指标都能通过驱动自带的用户态 DLL 获取。

若将来为 CPU 核心温度引入 PawnIO，必须满足（本次不实施）：

1. 完全可选：未安装时 Pulse 正常启动，GPU/内存/磁盘等功能不受影响；
2. 不自动安装、不静默提权；
3. 安装/卸载/签名/版本兼容单独评估，作为独立阶段。

---

## 9. 第三方依赖与许可证风险

| 依赖 | 分发方式 | 风险 | 处置 |
|---|---|---|---|
| `nvml.dll` | 随 NVIDIA 驱动安装，**不随包分发** | 低 | `LoadLibraryW` 动态加载，缺失即降级（现状） |
| `nvapi64.dll` | 同上 | 低 | 不引入（与 NVML 重叠） |
| ADLX DLL | 随 AMD 驱动安装，**不随包分发** | 中：不同驱动版本 ABI 差异 | 动态加载 + 版本检查 + 失败降级 |
| ADL (`atiadlxx.dll`) | 同上 | 中：已停止演进 | 首期不做 |
| IGCL | 随 Intel 驱动 | 中：公开资料少 | 需实机验证后再定 |
| LibreHardwareMonitor | C# / .NET 库（MPL-2.0） | **高**：违反"禁止 .NET"技术栈锁定；需 PawnIO 才有 CPU 传感器 | **不集成**；可参考其厂商 API 调用方式，但不引入代码 |

**分发原则**：仓库与发行包只包含 Pulse 自身二进制；所有厂商 DLL 由用户驱动提供，Pulse 仅按需 `LoadLibrary`，找不到就降级。绝不把厂商 DLL 打包进 GitHub Release。

---

## 10. 分阶段实施计划

| 阶段 | 内容 | 验收 | 风险 |
|---|---|---|---|
| **P1** | 数据模型扩展（§6 字段）+ `GpuType` 判定 + 主卡策略改 `GpuType` | 双卡本机：`isPrimary` 为 NVIDIA；Intel 卡 `type=Integrated`；`ctest` 全绿 | 低（纯扩展，UI 不改） |
| **P2** | `GpuProvider` 支持**多个**厂商后端 + 按 VendorId 匹配 + 单指标独立失败 | 注入假后端单测：一卡一后端、两卡两后端、后端初始化失败 | 中（改动聚合逻辑） |
| **P3** | NVIDIA 后端改为 PCI ID / 设备键匹配（替代名称匹配） | 本机 NVML 仍能对齐；改名不影响 | 低 |
| **P4** | 通用层增强：`QueryVideoMemoryInfo`（进程预算，可选展示）、共享内存展示 | 核显页显示"共享 8 GB"而非只显示 128 MB | 低 |
| **P5** | AMD 后端（ADLX，动态加载 + 版本检查） | **需要 AMD 实机**，否则不合并 | 高（无硬件） |
| **P6** | Intel 后端（IGCL 或 PDH 温度计数器） | 本机 Intel UHD 可测 | 中 |
| **P7** | UI：多 GPU 切换（详情页顶部选择器） | 双卡机器可切换查看 | 低 |

**建议顺序：P1 → P2 → P3 → P4**（不依赖新硬件，本机即可验收），P5/P6 待有硬件再排期。

---

## 11. 涉及的预计代码文件

| 文件 | 阶段 | 变更 |
|---|---|---|
| `src/core/model/SystemSnapshot.h` | P1 | `GpuInfo` 扩展字段 + `GpuType` |
| `src/platform/win/GpuEnumerator.{h,cpp}` | P1 | 补 `deviceId` / `subsystemId` / 共享内存上限 |
| `src/core/provider/IGpuProvider.h` | P2 | 新增 `IGpuVendorBackend`（保留旧接口过渡） |
| `src/platform/win/GpuProvider.{h,cpp}` | P1/P2/P3 | 多后端合并、厂商匹配、主卡策略 |
| `src/hardware/NvmlBackend.{h,cpp}` | P3 | 实现新契约，PCI/名称双匹配 |
| `src/hardware/AdlxBackend.{h,cpp}` | P5 | 新增 |
| `src/hardware/IgclBackend.{h,cpp}` | P6 | 新增 |
| `src/main.cpp` | P2 | 组装后端列表 |
| `src/ui/pages/GpuPage.cpp` | P7 | 多卡切换、共享内存展示 |
| `src/ui/pages/OverviewPage.cpp` | P1 | 主卡选择走 `GpuType` |
| `tests/tst_gpu_merge.cpp` | P2 | 新增：优先级/回退/失败隔离 |
| `tests/tst_gpu_type.cpp` | P1 | 新增：Integrated/Discrete 判定 |
| `src/platform/CMakeLists.txt` | P2 | 仅新增源文件；不新增链接库 |

---

## 12. 测试与验收标准

### 12.1 单元测试（不依赖硬件）

1. **合并优先级**：通用层有值 + 厂商层有值 → 取厂商层（温度类）；通用层有值、厂商层空 → 保留通用值。
2. **回退**：厂商后端初始化失败 → 使用率/显存仍 `Available`，温度类 `Unavailable` 且 `detail` 写明原因。
3. **失败隔离**：A 卡厂商读取抛错 → B 卡数据不受影响；同卡仅失败字段为 `Error`。
4. **类型判定**：DXGI 专用显存 ≥ 1 GB 且非 Intel → `Discrete`；Intel 且专用 ≤ 256 MB → `Integrated`；`SOFTWARE` 适配器必须被过滤。
5. **不伪造**：不支持字段必须 `status != Available`，`value == nullopt`。
6. **共享内存**：核显场景 `vramTotalBytes` 与 `sharedMemoryLimitBytes` 不混用。

### 12.2 实机验收

| 场景 | 本机可测 | 验收点 |
|---|---|---|
| NVIDIA 独显 + Intel 核显 | ✅ | 两张卡都出现；`isPrimary=NVIDIA`；核显 `Integrated` |
| 纯核显（禁用独显） | ✅（设备管理器可禁用） | 仅一张卡，无崩溃，温度 `N/A` + 原因 |
| 无 NVIDIA 驱动 | ✅（可模拟：重命名 nvml 不可行，需另测） | GPU 页仍显示使用率/显存，温度 `N/A` |
| AMD 独显 | ❌ 无硬件 | 待补 |
| Intel Arc 独显 | ❌ 无硬件 | 待补 |
| 多卡热切换（Optimus） | ⚠️ 部分可测 | 切换后不重复计数、不崩溃 |

### 12.3 非功能验收

- `pulse_core` 不出现任何厂商头文件（保持现状）。
- 无厂商 DLL 时启动时间不增加（`LoadLibrary` 失败要快）。
- GPU 模块异常不得影响 CPU/内存/磁盘/网络/电源采集（现有 `SamplerWorker` 已按 provider 隔离，需保持）。

---

## 附：本次审查使用的只读探测

| 探测 | 位置 | 结论 |
|---|---|---|
| DXGI 适配器枚举 | `D:\PulseProbe\dxgi_probe.cpp`（仓库外） | 双卡 + 软件适配器，LUID/显存/共享内存均可得 |
| PDH GPU 实例 | `Get-Counter` | LUID 小写，现有大小写不敏感匹配正确 |

未安装任何驱动、未修改注册表、未改动仓库代码。
---

## 13. 实施记录

### P1（已完成，commit `5027a3e`）

- `GpuType` / `SensorStatus` / `GpuSensorState` 落地，`GpuInfo` 扩展 15 个字段。
- 类型判定：厂商 + 设备名启发式（MinGW 无 `dxcore.h`，未用 DXCore `IsIntegrated`）。
- 显存口径拆分：专用容量/已用/使用率、共享上限/已用（共享已用无可靠来源 → `Unavailable`）。

### P2（已完成，本次提交）

**多后端注册**

```cpp
struct GpuProvider::Impl {
    std::vector<std::shared_ptr<core::IGpuSensorBackend>> backends;  // P2 前是单个槽位
};
GpuProvider(std::shared_ptr<IGpuSensorBackend>);                    // 兼容旧调用
GpuProvider(std::vector<std::unique_ptr<IGpuSensorBackend>>);       // 多后端注册
```

`initialize()` 逐个初始化后端，失败者从列表剔除并记录 `name: error`，**不影响**通用数据与其它后端。

**按 VendorId 匹配**

`IGpuSensorBackend` 新增 `virtual quint32 vendorId() const { return 0; }`（默认 0 = 不限制，保持旧实现可编译）。
`GpuDeviceKey { name, vendorId, deviceId, luidLow, luidHigh, vendorOrdinal }` 作为匹配键；后端可重写 `readSensors(key, out)`，默认退化为按名称匹配。

**同厂商多卡**

- `vendorOrdinals()` 为每块适配器计算同厂商内 0-based 序号，写入 `GpuDeviceKey.vendorOrdinal`。
- 采集侧对 `(backend, deviceName)` 做去重：同名卡只让第一个拿到厂商数据，第二个标记 `Unavailable`，**避免把 device 0 的数据复制给第二块卡**。
- 真正的 PCI ID 匹配留给 P3。

**优先级**：同一 VendorId 注册多个后端时按注册顺序取第一个；通用层（DXGI/PDH）始终优先于厂商层用于使用率与显存。

**未改变**：NVML 的采集指标与读取算法、GPU UI、CMake、其它模块。

**已知局限**：同名同厂商双卡时第二块拿不到厂商传感器（`Unavailable` + 原因），P3 用 PCI ID 解决。
### P3（已完成，本次提交）

**设备身份**

- DXGI 适配器补 `subSysId`，并新增 PCI 位置：`hasPciIdentity / pciBus / pciDevice / pciFunction`。
- 来源：SetupAPI 的 `SPDRP_BUSNUMBER` + `SPDRP_ADDRESS`（数值属性，非字符串解析、非本地化文本），配合 `SPDRP_HARDWAREID` 解析 `VEN_/DEV_/SUBSYS_`。
- `assignPciIdentities()`：只有 `(VendorId, DeviceId, SubSysId)` **唯一命中**时才赋值；同型号多卡时保持"身份未知"，绝不猜测。

**匹配**

- `GpuDeviceKey` 增加 PCI 字段；NVML 后端新增 `readSensors(key)`：
  - 有 PCI 身份 → 用 `nvmlDeviceGetPciInfo(_v3)` 比对 `bus/device`，命中唯一设备才读；
  - 有 PCI 身份但无命中 → 返回 false（宁缺勿错）；
  - 无 PCI 身份 → 退回 P2 的名称匹配 + 序号去重。
- 去重键升级：有 BDF 时用 `pci:bus:dev:func`，否则用设备名。

**实测**：Intel UHD `PCI 0:2.0`、NVIDIA RTX 3050 `PCI 1:0.0`；NVML 经 BDF 匹配后温度 56 °C（`tst_nvml_backend::providerMatchesNvmlByPciIdentity`）。

**局限**：同型号同子系统的双卡（三元组重复）仍无法从 SetupAPI 唯一确定 BDF，降级为"第二块无厂商数据"；真·双卡硬件未验证。
### P4（已完成，本次提交）

**NVML ABI 加固**

- 新增 `src/hardware/NvmlPciInfo.h`：复刻 `nvmlPciInfo_t` 并 `static_assert` 锁定 `domain=16 / bus=20 / device=24 / pciDeviceId=28 / pciSubSystemId=32`，结构体被误改会编译失败。
- 注释明确 v1/v2/v3 兼容依据：v1 只写前 36 字节，我们只读这 5 个字段。
- `readSensors(key)` 增加范围校验：`bus ≤ 0xFF`、`device ≤ 0x1F`；越界直接拒绝。
- **PCI domain 假设显式化**：仅接受 `domain == 0` 的设备；非预期 domain 视为不匹配（宁缺勿错），不参与比较也不合并。

**资源管理**

- 新增 `NvmlBackend::releaseModule()`：先 `nvmlShutdown`、再把全部函数指针置空、最后 `FreeLibrary`（防悬空调用）。
- `initialize()` 幂等（已初始化直接返回 true）；`LoadLibrary` 成功后所有失败路径统一走 `releaseModule()`，不再泄漏模块引用。
- 析构复用同一释放路径。

**测试**

- `tst_nvml_backend`：ABI 偏移、v1 只写 36 字节模拟、越界 BDF 拒绝、按 BDF 命中真实设备、重复 initialize。
- `tst_gpu_enumerator`：身份矩阵（同型号同 SubSysId / 同型号不同 SubSysId / 不同型号 / 无 SetupAPI 记录）、后端读取失败隔离、Provider 重复初始化。

**未做（明确暂缓）**：`nvmlDeviceGetHandleByPciBusId_v2` 直取、AMD/Intel 后端、UI 改动、PawnIO。