# Phase 4 实施计划：Storage & Network

> 依据 `docs/DEVELOPMENT.md §6`。本文件为**调研、规划与架构衔接审查**，不含业务代码。
> 调研环境：Windows 10/11 x64、**非管理员**会话、MinGW GCC 13.1.0；探测程序为临时工程（`D:\PulseProbe`），未进入仓库。
>
> 修订历史：
> - v2：并入审核意见（SATA 类型识别、HealthState 契约、USB/RAID 不强判、网络口径、盘卷拆分、采样周期）。
> - v3：基于真实代码完成架构衔接审查（消费者清单、Metric 现状、迁移与影响文件）。
> - **v4（2026-11-13）：落实项目负责人最终决策** —— Stale 呈现规范、Metric 辅助函数边界、删除 `StorageInfo`、Overview STORAGE 聚合口径。

## 0. 最终决策（前置，不再讨论）

1. SMART **默认不提权**，不弹 UAC；能读则读，读不到 `N/A` + 原因。
2. 磁盘读写速度优先 PDH `PhysicalDisk`。
3. 型号 / 类型 / 容量优先 Windows 原生接口。
4. 网络速率用 PDH 或 IP Helper；累计 = **Pulse 本程序会话累计**（上/下行分别），按采样间隔积分。
5. **介质类型**：`StorageDeviceSeekPenaltyProperty` 优先；必要时 `Get-PhysicalDisk`/WMI COM 作**低频初始化回退**；都不可靠才 `Unknown`。**WMI 不进采样循环**。
6. **健康状态**：`HealthState { Unknown, Good, Warning, Critical }` + 保留原始 Critical Warning 字节。
7. **USB / RAID / 虚拟磁盘**：不按 `BusType` 预判，一律实际查询，失败记原因。
8. **网络范围**：物理 Ethernet(6) / Wi-Fi(71) 且 `Up`，用 `GetIfTable2` 属性识别；虚拟网卡可在详情页展示，**不计入 Overview 合计**。
9. **模型拆分**：物理盘与逻辑卷分开；跨盘卷只存一份。
10. **采样周期**：基础信息仅初始化；温度 3–5 s；健康 10–30 s；读写与网络沿用 1 s。
11. **Stale 呈现**：保留上次成功值 + 低干扰「旧数据」标记 + tooltip 显示**真实采样时间**；不用警告色；新数据到达即恢复。
12. **Metric 辅助函数**：`isAvailable()` 行为保持不变；新增 `isFresh()`（`status == Available`）；`hasValue()` 与 `isAvailable()` 语义重复，**不新增**。
13. **删除 `StorageInfo`**：`SystemSnapshot` 改用 `physicalDisks` + `volumes`，**不保留兼容层**。
14. **Overview STORAGE 口径**：总容量按物理盘合计；已用只统计**完全归属单盘**的卷；跨盘卷不重复计算；若无法可靠算出完整已用 → 合计已用显示 `N/A`。
15. **Stale 标记**：数值旁一个小圆点，`secondaryText` 色；tooltip `Last sampled: HH:mm:ss`（真实采样时间）。
16. **采样节奏**：温度 / 健康周期固定按 §8.3 执行，**不在 Settings 页面暴露**。

---

## 1. Storage 页面最终功能清单

| 指标 | 来源 | 本机状态 |
|---|---|---|
| 磁盘枚举 / 编号 | `\\.\PhysicalDriveN` | ✅ 2 块 |
| 型号 | `StorageDeviceProperty.ProductIdOffset` | ✅ |
| 总线类型 | `BusType` | ✅ NVMe(17) |
| 介质类型 | `SeekPenalty` 优先 | ✅ SSD |
| 总容量 | `IOCTL_DISK_GET_LENGTH_INFO` | ✅ |
| 卷 / 已用 / 可用 | 卷枚举 + `GetDiskFreeSpaceEx` | ✅ |
| 读写速度 | PDH `PhysicalDisk` | ✅ |
| 温度 | NVMe SMART log | ✅ 50 °C / 43 °C |
| 健康状态 | NVMe Critical Warning + 原始字节 | ✅ `0x00` → Good |

不做：完整 SMART 属性表、寿命预测、坏道扫描、分区管理。

---

## 2. 磁盘温度读取方案对比

| 方案 | 适用 | 权限 | 本机实测 | 结论 |
|---|---|---|---|---|
| `IOCTL_STORAGE_QUERY_PROPERTY` + `StorageDeviceProtocolSpecificProperty`（NVMe SMART log `0x02`） | NVMe | **普通权限可用** | ✅ 50 / 43 °C | **首选** |
| `IOCTL_STORAGE_PROTOCOL_COMMAND` | NVMe | 通常需管理员 | ⏳ 未验证 | 备选 |
| `IOCTL_SMART_RECEIVE_DRIVE_DATA` | SATA/PATA | 本机被拒 | ❌ `ACCESS_DENIED(5)` | SATA 走它，失败即 `N/A` |
| `Get-StorageReliabilityCounter` | 全部 | 需管理员 | ❌ 被拒 | 不采用 |

返回结构：`STORAGE_PROTOCOL_DATA_DESCRIPTOR`（`Version` 4B + `Size` 4B + `STORAGE_PROTOCOL_SPECIFIC_DATA`），日志页在 `8 + ProtocolDataOffset`。
字段：`[0]` Critical Warning、`[1..2]` 复合温度（K）、`[5]` Percentage Used。

---

## 3. 磁盘健康状态（最终契约）

```cpp
enum class HealthState { Unknown, Good, Warning, Critical };

struct DiskHealth {
    HealthState state = HealthState::Unknown;
    quint8 rawCriticalWarning = 0;   // 保留原始字节
    quint8 percentageUsed = 0;       // 磨损信息，仅展示
    QString detail;                  // 如 "NVMe critical warning 0x00"
};
```

| Bit | 含义 | `state` |
|---|---|---|
| — | `0x00` | **Good** |
| 0 | Available spare 低于阈值 | Warning |
| 1 | 温度超过阈值 | Warning |
| 2 | 可靠性下降 | Critical |
| 3 | 介质只读 | Critical |
| 4 | 易失内存备份失败 | Critical |
| 5 | 持久内存只读 | Critical |
| 6–7 | 保留 | 忽略 |

**歧义消除**
1. Bit 1 ⇒ `Warning`，这是设备自身报告的温度告警。
2. **UI 展示阈值不得改写 `state`**。
3. 温度与健康相互独立：温度 85 °C 但 `raw == 0` 时 `state` 仍为 `Good`。
4. 多位取最严重（Critical > Warning > Good）。
5. 读取失败 / 非 NVMe 且无其它来源 ⇒ `Unknown`。

---

## 4. 本机实际探测结果（非管理员）

| 探测项 | 结果 |
|---|---|
| `Win32_DiskDrive` | 2 盘：`ZHITAI TiPlus5000 1TB`(953.9 GB, Index 0)、`PCIe SSD`(476.9 GB, Index 1) |
| `Get-PhysicalDisk` | ✅ MediaType=SSD、BusType=NVMe、HealthStatus=Healthy |
| `StorageDeviceProperty` | ✅ `busType=17`、型号正确 |
| `StorageDeviceSeekPenaltyProperty` | ✅ 两盘 `IncursSeekPenalty=0` → SSD |
| NVMe SMART | ✅ 盘 0：50 °C / cw=0x00 / used=1%；盘 1：43 °C / cw=0x00 / used=5% |
| `IOCTL_SMART_RECEIVE_DRIVE_DATA` | ❌ `ACCESS_DENIED(5)` |
| `Get-StorageReliabilityCounter` | ❌ 非管理员被拒 |
| PDH `PhysicalDisk` | ✅ `0 d:`、`1 c:`、`_total` |
| 盘符映射 | ✅ 盘 0→`D:`（953.9 GB / 可用 100.9 GB）；盘 1→`C:`（444.3 GB / 可用 232.5 GB） |
| PDH `Network Interface` | ✅ 实例名 = 适配器描述（小写） |
| 网卡数量 | 12 个，多数为虚拟（VMware ×5、TAP ×3、Radmin、Bluetooth） |

踩坑：`SeekPenalty` 输入必须是 12 字节 `STORAGE_PROPERTY_QUERY`，8 字节返回 `ERROR_BAD_LENGTH(24)`。

**未验证**：SATA 温度/健康、USB 桥接透传、RAID 控制器、`IOCTL_STORAGE_PROTOCOL_COMMAND`、跨盘卷。

---

## 5. 型号 / 类型 / 容量

| 项 | 方案 | 备注 |
|---|---|---|
| 型号 | `StorageDeviceProperty.ProductIdOffset` | 无 WMI |
| 总线类型 | `BusType` | 仅展示与选路 |
| 介质类型 | ① `SeekPenalty` → ② 初始化阶段一次 `Get-PhysicalDisk.MediaType` → ③ `Unknown` | ①②不进 1 s 循环 |
| 总容量 | `IOCTL_DISK_GET_LENGTH_INFO` | 无需管理员 |
| 卷容量 | 卷枚举 + `GetDiskFreeSpaceEx` | 纯 Win32 |

---

## 6. 读写速度

- `\PhysicalDisk(<instance>)\Disk Read|Write Bytes/sec`。
- 实例名 `<盘号> <盘符>`（`0 d:`）；无盘符为 `2 `；`_total` 忽略。
- 取首个空格前整数 = `PhysicalDriveN`；首帧丢弃（PDH 比率需两帧）。

---

## 7. Network 技术方案

| 指标 | 方案 |
|---|---|
| 枚举 | IP Helper `GetIfTable2` |
| 物理网卡 | `Type ∈ {6, 71}` 且 `OperationalStatus == Up`；不用名称关键词 |
| 速率 | 两次采样字节差 / 时间差 |
| 会话累计 | 累加正增量（上/下行分开） |
| 虚拟网卡 | 详情页可展示（标灰），不计入 Overview 合计 |

**边界**：回绕/重置（当前 < 上次 → 丢弃该轮增量）；接口消失（移出集合，累计不并入他人）；新接口（从 0 起）；长间隔（> 5×采样周期 → 丢弃该轮）。

---

## 8. 数据模型

### 8.1 盘卷解耦

```cpp
struct VolumeInfo {
    QString mountPoint;               // "C:\"
    QString label;
    quint64 totalBytes = 0;
    quint64 freeBytes = 0;
    std::vector<int> diskIndices;     // 落在哪些物理盘（可能多个）
};

enum class MediaKind { Unknown, Ssd, Hdd };

struct PhysicalDiskInfo {
    int index = 0;                    // PhysicalDriveN
    QString model;
    QString busType;                  // 展示用：NVMe / SATA / USB / RAID
    MediaKind media = MediaKind::Unknown;
    quint64 totalBytes = 0;

    Metric<double> temperatureC;
    qint64 temperatureSampledAtMs = 0;      // 上次**成功**采样时间（epoch ms，0=从未）

    DiskHealth health;
    qint64 healthSampledAtMs = 0;           // 上次**成功**采样时间

    Metric<double> readBytesPerSec;
    Metric<double> writeBytesPerSec;
};
```

- `PhysicalDiskInfo` **不含** `volumes`；关联通过 `VolumeInfo.diskIndices`。
- 跨盘卷只存一份。
- **时间戳只属于"上次成功采样"，不得用 UI 刷新时间代替**（决策 11）。

### 8.2 SystemSnapshot

```cpp
struct SystemSnapshot {
    qint64 timestampMs = 0;
    CpuInfo cpu;
    std::vector<GpuInfo> gpus;
    MemoryInfo memory;
    std::vector<PhysicalDiskInfo> physicalDisks;   // 替代 drives
    std::vector<VolumeInfo> volumes;                // 新增
    std::vector<NetworkInfo> network;
    PowerInfo power;
};
```

**不变量**
1. 温度/健康/读写速度只按物理盘统计一次。
2. `VolumeInfo` 与 `PhysicalDiskInfo` 通过 `diskIndices`/`index` 关联，两侧不复制对方可变数据。
3. 跨盘卷不参与任何单盘的"已用"计算。

### 8.3 采样周期与状态

| 数据 | 周期 | 节流时 |
|---|---|---|
| 清单/型号/类型/容量 | 初始化一次 | `Available`（静态） |
| 温度 | 3–5 s | `Stale` + 上次值 + `temperatureSampledAtMs` |
| 健康 | 10–30 s | `Stale` + 上次值 + `healthSampledAtMs` |
| 读写速度 | 1 s | 每帧都采 |
| 网络速率/累计 | 1 s | 每帧都采 |

> 温度 / 健康的采样周期固定按上表执行，**不在 Settings 页面暴露**（决策 16）。

### 8.4 Overview STORAGE / NETWORK 聚合口径（最终）

**STORAGE**
- 总容量 = Σ 所有物理盘 `totalBytes`（有值者）。
- 已用 = Σ（完全归属单盘的卷的已用）。
- **存在跨盘卷时**：无法保证"完整已用"，则**合计已用显示 `N/A`**（不猜、不部分求和冒充总数）。
- 若所有物理盘都无法提供容量 → 卡片显示 `N/A`。

**NETWORK**
- 只汇总物理 Ethernet / Wi-Fi（`Up`）的速率与会话累计。
- 虚拟网卡不出现在 Overview 合计中（详情页可见）。

---

## 9. 兼容性与降级

| 设备 | 型号 | 类型 | 容量 | 读写 | 温度 | 健康 |
|---|---|---|---|---|---|---|
| NVMe SSD（已验证） | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| SATA SSD/HDD | ✅ | ✅（待实机验证） | ✅ | ✅ | 视 SMART 权限 | 视 SMART 权限 |
| USB 硬盘盒 | ✅ | 视桥接 | ✅ | ✅ | 视透传 | 视透传 |
| RAID 后 | 可能为虚拟盘 | 视控制器 | ✅ | ✅ | 通常不可用 | 通常不可用 |
| 虚拟磁盘 | ✅ | Unknown | ✅ | ✅ | 不可用 | 不可用 |

**原则**：以实际查询结果为准，不得按 `BusType` 预判。

### 9.1 失败原因的表示（不进 Metric）

`Metric.detail` 用带前缀的字符串：

```
AccessDenied (5) | SATA SMART needs admin
Unsupported | NVMe SMART not supported by device
DeviceNotPresent | open \\.\PhysicalDrive2 failed (2)
QueryFailed (31) | IOCTL_STORAGE_QUERY_PROPERTY
Throttled (5s) | last sampled 14:03:22
```

---

## 10. 测试计划与验收

**单元测试（纯函数）**
- NVMe SMART 解析（温度/CW/磨损；非法 Kelvin → 无效）。
- CW → `HealthState`（含多位取最严重；bit1 只到 Warning）。
- PDH 实例名解析。
- 网络增量（正常/回绕/消失/新增/长间隔）与会话累计。
- 卷-盘视图构建（1:1、1:N、跨盘卷不计入单盘已用）。
- **Overview 聚合**：全单盘归属 → 合计正常；含跨盘卷 → 已用为 `N/A`。
- **Stale 语义**：节流 → `Stale` + 保留值 + 时间戳不变；成功后再更新。

**真机验证**
- 2 块 NVMe：温度/健康/容量/读写与 `Get-PhysicalDisk`、任务管理器对照。
- 网络：下载时 WLAN 速率上升；断网不崩溃、累计不跳变。
- Stale：观察温度 3–5 s 更新节奏，节流帧上「旧数据」标记出现，tooltip 时间为上次采样时刻。

**验收标准**
1. 两块 NVMe 温度与健康正确，**非管理员**运行。
2. SATA 读不到时 `N/A` + 原因，不崩溃不伪造。
3. 读写速度与任务管理器同量级。
4. 会话累计单调不减（重置除外）。
5. 节流期间显示旧值 + 标记 + 真实时间；新数据到达后恢复。
6. Debug/Release 0 warning，`ctest` 全绿。

---

## 11. 尚未验证

| 项 | 状态 |
|---|---|
| SATA 温度/SMART | **未实机验证**（本机无设备） |
| USB 桥接透传 | 未验证 |
| RAID 控制器 | 未验证 |
| `IOCTL_STORAGE_PROTOCOL_COMMAND` | 未验证，暂不采用 |
| 跨盘卷 | 未验证（本机无），按 §8.1/§8.4 实现 |

---

## 12. 架构衔接审查结论（基于现有代码，v3 结论 + v4 决策）

| 事实 | 位置 | 影响 |
|---|---|---|
| `StorageInfo` 定义 | `SystemSnapshot.h:47-59`，含 `healthPercent` | **删除**（决策 13） |
| 消费者 | `StoragePage.cpp:58-88`、`OverviewPage.cpp:155-167` | 需改写 |
| `Stale` 无生产者 | 全仓 0 处赋值 | Phase 4 起由 Storage provider 产出 |
| `Metric::isAvailable()` = `value.has_value()` | `DataStatus.h:27` | **保持不变**（决策 12） |
| 无序列化/持久化 | 全仓无 JSON/QSettings 存快照 | 无兼容包袱，可整体替换 |
| 跨线程整体拷贝 | `QueuedConnection` + `qRegisterMetaType` | 新成员类型无需单独注册 |
| 测试无旧模型断言 | `tests/` 无 `drives/mediaType/healthPercent` | 改名影响极小 |

**结论**：直接替换，不做兼容层。

---

## 13. Metric / 状态语义（最终）

### 13.1 函数边界（决策 12）

| 函数 | 处理 |
|---|---|
| `isAvailable()` | **保持** `return value.has_value();`，不得修改 |
| `isFresh()` | **新增**：`return status == DataStatus::Available;` |
| `hasValue()` | **不新增**（与 `isAvailable()` 完全重复） |

`isFresh()` 是唯一新增的 Metric API，用于区分"本轮新采"与"过期保留"。

### 13.2 状态矩阵

| 场景 | status | value | 时间戳 |
|---|---|---|---|
| 本轮采到 | `Available` | 新值 | **更新** |
| 节流跳过 | `Stale` | 上次值 | **不更新** |
| 从未采到 | `Loading` | 空 | 0 |
| 明确不可用 | `Unavailable` | 空 | 0 |
| 采集异常 | `Error` | 空 | 0 |
| 设备消失 | `Unavailable` | 空 | 0 |

规则：**失败不保留旧值**（避免把陈旧数据当现状）；只有节流产生 `Stale`。

### 13.3 Stale 的 UI 规范（决策 11）

- 数值：继续显示上次成功值（不置灰、不替换为 `N/A`）。
- 标记：数值旁显示一个**小圆点**（唯一方案，不提供其它形态），颜色用 `secondaryText`，**不使用 `warning`/`danger` 色**。
- Tooltip：`Last sampled: HH:mm:ss`（时间来自 `temperatureSampledAtMs` / `healthSampledAtMs`，**不是 UI 刷新时间**）。
- 恢复：下一帧 `Available` 时标记消失，tooltip 更新为新时间。
- 影响组件：`MetricTile`（详情页）与 `MetricCard`（Overview）需要能感知 `status`，当前只判断 `value.has_value()`。

### 13.4 `UnavailableReason`

不进入 `Metric<T>`；原因写 `detail`（见 §9.1）。理由：`Metric` 被 20+ 字段共用，加枚举会波及 Phase 2/3 已完成部分。

---

## 14. 编码影响范围（真实文件）

| 文件 | 变更 | 原因 |
|---|---|---|
| `src/core/model/DataStatus.h` | 改 | 新增 `isFresh()`（唯一改动） |
| `src/core/model/SystemSnapshot.h` | 改 | 删 `StorageInfo`；加 `PhysicalDiskInfo`/`VolumeInfo`/`DiskHealth`/`MediaKind`；`drives` → `physicalDisks` + `volumes` |
| `src/core/provider/IStorageProvider.h` | 新增 | 采集契约 |
| `src/core/provider/INetworkProvider.h` | 新增 | 采集契约 |
| `src/platform/win/StorageProvider.{h,cpp}` | 新增 | 枚举 / IOCTL / 卷映射 / PDH / 节流 |
| `src/platform/win/StorageParsing.{h,cpp}` | 新增 | SMART 解析、CW→HealthState、实例名解析（纯函数） |
| `src/platform/win/NetworkProvider.{h,cpp}` | 新增 | `GetIfTable2` + 会话累计 + 过滤 |
| `src/platform/CMakeLists.txt` | 改 | 注册新源文件 |
| `src/app/SamplerWorker.{h,cpp}` | 改 | 注入 storage/network provider |
| `src/app/MonitorService.{h,cpp}` | 改 | 透传 |
| `src/main.cpp` | 改 | 装配 |
| `src/ui/pages/StoragePage.{h,cpp}` | 改 | 多盘 + 卷列表 + 温度/健康 |
| `src/ui/pages/NetworkPage.{h,cpp}` | 改 | 会话累计、过滤、虚拟网卡标灰 |
| `src/ui/pages/OverviewPage.cpp` | 改 | STORAGE/NETWORK 按 §8.4 聚合 |
| `src/ui/widgets/MetricTile.{h,cpp}` | 改 | Stale 标记 + tooltip 时间 |
| `src/ui/widgets/MetricCard.{h,cpp}` | 改 | Overview 卡片的 Stale 标记 |
| `tests/tst_storage_parsing.cpp` | 新增 | 解析与映射 |
| `tests/tst_network_accumulator.cpp` | 新增 | 增量/累计 |
| `tests/tst_pages.cpp` | 可能改 | 页面断言 |
| `tests/CMakeLists.txt` | 改 | 注册新测试 |

**不改**：`Metric` 的既有字段与 `isAvailable()`、CPU/GPU/Memory/Power 代码、`SnapshotStore`。

---

## 15. 开发顺序

| # | 内容 | 验收 |
|---|---|---|
| T1 | `DataStatus::isFresh()` + 模型改造（删 StorageInfo，加新结构，改 2 个 UI 消费者使其可编译） | 双构建通过、`ctest` 全绿 |
| T2 | `StorageParsing` 纯函数 + 单测 | 解析/映射单测通过 |
| T3 | `StorageProvider`：枚举、型号、SeekPenalty、容量、PDH 速度 | 本机 2 盘有值 |
| T4 | NVMe 温度 + 健康 + 节流（Stale + 时间戳） | 本机温度/健康正确，非管理员 |
| T5 | SATA 路径与失败原因（本机不可验证，标注） | 分支覆盖 + 文档标注 |
| T6 | `NetworkProvider` + 会话累计 | 速率与累计正确 |
| T7 | UI：Storage/Network 页 + Overview 聚合 + Stale 标记 | 真机截图 + 对照 |
---

## 16. 执行状态（T1–T7 已完成）

| Task | 结果 |
|---|---|
| T1 | ✅ 删除 `StorageInfo`，新增 `PhysicalDiskInfo`/`VolumeInfo`/`DiskHealth`/`MediaKind`；`Metric::isFresh()` 落地 |
| T2 | ✅ `StorageParsing` 纯函数 + 6 个单测（SMART 解析、Kelvin 换算、CW→HealthState、PDH 实例名） |
| T3 | ✅ `StorageProvider`：盘枚举、型号、SeekPenalty、容量、卷映射、PDH 读写 |
| T4 | ✅ NVMe 温度（实测 45–50 °C）与健康（cw=0x00 → Good）；4 s/15 s 节流产生 `Stale` + 真实采样时间 |
| T5 | ✅ SATA 路径走 `SMART_RCV_DRIVE_DATA`，失败带原因码（本机无 SATA，未实机验证） |
| T6 | ✅ `NetworkProvider`：`GetAdaptersAddresses` + PDH 速率积分；会话累计按 `速率 × 间隔` |
| T7 | ✅ Storage/Network 页与 Overview 聚合接线；`MetricTile` 增加 Stale 小圆点 + tooltip |

实现偏差（相对 v4 计划）：

1. **`GetIfTable2` 在 MinGW 13 头文件中不可用**（实测编译失败），改用 `GetAdaptersAddresses` 取适配器属性 + PDH 取速率；会话累计改为"速率 × 间隔"积分（与决策 4 的表述一致）。
2. **"物理网卡"判定**：因无法取得 `MIB_IF_ROW2.InterfaceAndOperStatusFlags.HardwareInterface`，改为"有 PDH 计数器 + 类型 ∈ {6, 71} + Up"；实测可排除 VMware / Radmin 等虚拟适配器（它们没有对应 PDH 实例）。
3. **虚拟网卡不再出现在详情页**（v4 曾允许"标灰展示"），因为它们连 PDH 计数器都没有，无法给出速率。