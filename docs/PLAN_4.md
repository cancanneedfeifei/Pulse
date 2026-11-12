# Phase 4 实施计划：Storage & Network

> 依据 `docs/DEVELOPMENT.md §6`。本文件为**调研与规划**，不含业务代码。
> 调研环境：Windows 10/11 x64、**非管理员**会话、MinGW GCC 13.1.0；探测程序为临时工程（`D:\PulseProbe`），未进入仓库。
> 修订：v2（2026-11-13），并入审核意见：SATA 类型识别、HealthState 契约、USB/RAID 不强判、网络统计口径、数据模型拆分、采样周期。

## 0. 已确认决策（前置，不再讨论）

1. SMART **默认不提权**，不弹 UAC；普通权限能读什么就读什么，读不到显示 `N/A` 并给出原因。
2. 磁盘读写速度优先 PDH `PhysicalDisk`。
3. 型号 / 类型 / 容量优先 Windows 原生接口。
4. 网络实时速率使用 PDH 或 IP Helper；累计流量 = **Pulse 本程序会话累计**（上/下行分别统计），按采样间隔积分，处理重置/消失/回绕。
5. **介质类型判定**：优先 `StorageDeviceSeekPenaltyProperty`；必要时用 `Get-PhysicalDisk` / WMI COM 做**低频初始化回退**；两者都不可靠才显示 `Unknown`。
   **WMI 不得进入实时采样循环**。
6. **健康状态**：新增 `HealthState { Unknown, Good, Warning, Critical }` 契约，并保留原始 Critical Warning 字节。
7. **USB / RAID / 虚拟磁盘**：不按 `BusType` 直接判死；一律尝试协议透传，按**实际查询结果**决定，失败记录原因码。
8. **网络统计范围**：物理 Ethernet / Wi-Fi 且 `OperationalStatus == Up`，用 `GetIfTable2` 的接口属性识别，**不依赖名称关键词**；虚拟网卡可在详情页展示但不计入 Overview 合计。
9. **数据模型**：拆分 `PhysicalDiskInfo` 与 `VolumeInfo`；一个物理盘可有多个卷，一个卷也可能跨多个物理盘。
10. **采样周期**：基础信息仅初始化；温度 3–5 s；健康 10–30 s；读写速度与网络沿用现有 1 s 采样。

---

## 1. Storage 页面最终功能清单

| 指标 | 来源 | 本机状态 |
|---|---|---|
| 磁盘枚举 / 编号 | `\\.\PhysicalDriveN` | ✅ 2 块 |
| 型号 | `IOCTL_STORAGE_QUERY_PROPERTY` → `StorageDeviceProperty` | ✅ |
| 总线类型 | 同上 `BusType` | ✅ NVMe(17) |
| 介质类型 | `StorageDeviceSeekPenaltyProperty` 优先 | ✅ SSD |
| 总容量 | `IOCTL_DISK_GET_LENGTH_INFO` | ✅ |
| 卷 / 已用 / 可用 | 卷枚举 + `GetDiskFreeSpaceEx` | ✅ |
| 实时读写速度 | PDH `PhysicalDisk(<index> ...)` | ✅ |
| 温度 | NVMe SMART/Health log | ✅ 50 °C / 43 °C |
| 健康状态 | NVMe Critical Warning + 原始字节 | ✅ `0x00` → Good |

不做：完整 SMART 属性表、寿命预测曲线、坏道扫描、分区管理。

---

## 2. 磁盘温度读取方案对比

| 方案 | 适用设备 | 权限 | 本机实测 | 结论 |
|---|---|---|---|---|
| `IOCTL_STORAGE_QUERY_PROPERTY` + `StorageDeviceProtocolSpecificProperty`（NVMe SMART log `0x02`） | NVMe | **普通权限可用** | ✅ 50 °C / 43 °C | **首选** |
| `IOCTL_STORAGE_PROTOCOL_COMMAND`（NVMe 直通） | NVMe | 通常需管理员 | ⏳ 未验证 | 备选 |
| `IOCTL_SMART_RECEIVE_DRIVE_DATA`（ATA SMART） | SATA / PATA | 本机被拒 | ❌ `ACCESS_DENIED(5)` | SATA 走它，失败即 `N/A` + 原因 |
| `Get-StorageReliabilityCounter`（CIM） | 全部 | 需管理员 | ❌ 被拒 | 不采用 |

NVMe 返回结构：`STORAGE_PROTOCOL_DATA_DESCRIPTOR`（`Version` 4B + `Size` 4B + `STORAGE_PROTOCOL_SPECIFIC_DATA`），日志页位于 `8 + ProtocolDataOffset`。
日志页：`[0]` Critical Warning、`[1..2]` 复合温度（Kelvin）、`[5]` Percentage Used。

---

## 3. 磁盘健康状态

### 3.1 数据契约（已确认）

```cpp
enum class HealthState { Unknown, Good, Warning, Critical };

// StorageInfo / PhysicalDiskInfo 增加：
HealthState healthState = HealthState::Unknown;  // 语义化状态
QString healthDetail;                            // 人类可读说明
quint8 healthRawCriticalWarning = 0;             // 保留原始字节，便于诊断
```

### 3.2 NVMe Critical Warning 位映射

| Bit | 含义 | HealthState |
|---|---|---|
| — | `0x00`（无告警） | **Good** |
| 0 | Available spare 低于阈值 | Warning |
| 1 | 温度超过阈值 | **Warning**（温度另在温度指标展示，不直接等同整体健康恶化） |
| 2 | 可靠性下降（Reliability degraded） | **Critical** |
| 3 | 介质只读（Media in read-only mode） | **Critical** |
| 4 | 易失内存备份失败 | **Critical** |
| 5 | 持久内存区域只读 | **Critical** |
| 6–7 | 保留 | 忽略 |

规则补充：
- 查询失败 / 非 NVMe 且无其它可靠来源 → `Unknown`，UI 显示 `N/A`。
- `Percentage Used` **仅作磨损信息展示**，不参与健康判定。
- 温度异常本身不改写 `healthState`，由温度指标与详情说明承载。
- 多位同时置位时取**最严重**等级（Critical > Warning > Good）。

---

## 4. 本机实际探测结果（非管理员）

| 探测项 | 结果 |
|---|---|
| `Win32_DiskDrive` | 2 盘：`ZHITAI TiPlus5000 1TB`(953.9 GB, Index 0)、`PCIe SSD`(476.9 GB, Index 1) |
| `Get-PhysicalDisk` | ✅ `MediaType=SSD`、`BusType=NVMe`、`HealthStatus=Healthy` |
| `StorageDeviceProperty` | ✅ `busType=17`、型号正确 |
| `StorageDeviceSeekPenaltyProperty` | ✅ 两盘 `IncursSeekPenalty=0` → SSD（**新方案依据已可用**） |
| NVMe SMART（ProtocolSpecific） | ✅ 盘 0：50 °C / cw=0x00 / used=1%；盘 1：43 °C / cw=0x00 / used=5% |
| `IOCTL_SMART_RECEIVE_DRIVE_DATA` | ❌ `ACCESS_DENIED(5)` |
| `Get-StorageReliabilityCounter` | ❌ 非管理员被拒 |
| PDH `PhysicalDisk` | ✅ 实例 `0 d:`、`1 c:`、`_total` |
| 盘符映射 | ✅ 盘 0 → `D:`（953.9 GB，可用 100.9 GB）；盘 1 → `C:`（444.3 GB，可用 232.5 GB） |
| PDH `Network Interface` | ✅ 实例名为适配器描述（小写） |
| `Get-NetAdapterStatistics` | ✅ WLAN 累计 3,400,738,423 收 / 459,145,811 发 |
| 网卡数量 | 12 个，多数为虚拟（VMware ×5、TAP ×3、Radmin、Bluetooth） |

踩坑记录：`StorageDeviceSeekPenaltyProperty` 的输入必须是 12 字节的 `STORAGE_PROPERTY_QUERY`（含 `AdditionalParameters` 与填充），传 8 字节会得到 `ERROR_BAD_LENGTH(24)`。

**未在本机验证**：SATA SSD / HDD 的温度与 SMART、USB 硬盘盒、RAID 控制器透传、`IOCTL_STORAGE_PROTOCOL_COMMAND`。

---

## 5. 磁盘型号、类型、容量

| 项 | 方案 | 备注 |
|---|---|---|
| 型号 | `StorageDeviceProperty.ProductIdOffset` | 无 WMI 依赖，实测正确 |
| 总线类型 | `BusType`（17=NVMe、11=SATA、7=USB、8=RAID） | **仅用于展示与选路，不作为"能否读数"的判断依据** |
| 介质类型 | ① `StorageDeviceSeekPenaltyProperty`：`IncursSeekPenalty=1` ⇒ HDD，`0` ⇒ SSD<br>② 失败时用 `Get-PhysicalDisk.MediaType`（WMI COM）**仅在初始化阶段**查一次并缓存<br>③ 仍不可靠 ⇒ `Unknown` | ①②都不进入 1 s 采样循环 |
| 总容量 | `IOCTL_DISK_GET_LENGTH_INFO` | 无需管理员 |
| 卷 / 已用 / 可用 | 卷枚举 → `IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS` 关联盘号 → `GetDiskFreeSpaceEx` | 纯 Win32 |

---

## 6. 磁盘实时读写速度

- 计数器：`\PhysicalDisk(<instance>)\Disk Read Bytes/sec` / `Disk Write Bytes/sec`。
- 实例名格式：`<PhysicalDrive 编号> <盘符列表>`，如 `0 d:`、`1 c:`；无盘符时为 `2 `。
- 关联：取首个空格前的整数 = `PhysicalDriveN` 的 N；`_total` 忽略。
- 首批采样丢弃：PDH 比率计数器需要两次采样。
- 与温度/健康一样按**物理盘**归属统计，不随卷重复计算。

---

## 7. Network 页面技术方案

| 指标 | 方案 |
|---|---|
| 适配器枚举 | IP Helper `GetIfTable2`（`ifIndex`、`Description`、`Type`、`OperationalStatus`、`TransmitLinkSpeed`、收发字节） |
| 物理网卡识别 | **依据接口属性**：`Type ∈ {IF_TYPE_ETHERNET_CSMACD(6), IF_TYPE_IEEE80211(71)}` 且 `OperationalStatus == IfOperStatusUp`；**不使用名称关键词** |
| 实时速率 | 相邻两次采样字节差 / 时间差 |
| 会话累计 | 累加每次正增量（上/下行分开） |
| 虚拟网卡 | 详情页可展示（标灰），**不计入 Overview 合计** |

**边界处理**
- 计数器回绕 / 重置：`当前 < 上次` 时丢弃该次增量，不产生负值。
- 接口消失：从活跃集合移除；其累计值不并入其它接口。
- 新接口出现：从 0 开始累计，不追溯历史。
- 休眠唤醒：以时间差判断，若间隔 > 5×采样周期则丢弃该轮增量（避免长时间停机造成速率尖峰）。

---

## 8. 数据模型与架构

### 8.1 模型拆分（已确认）

```cpp
struct VolumeInfo {
    QString mountPoint;      // "C:\"
    QString label;
    quint64 totalBytes = 0;
    quint64 freeBytes = 0;
    bool spansMultipleDisks = false;   // 该卷是否跨物理盘
};

struct PhysicalDiskInfo {
    int index = 0;                   // PhysicalDriveN
    QString model;
    BusTypeRef busType;              // 仅展示
    MediaKind media;                 // SSD / HDD / Unknown
    quint64 totalBytes = 0;
    Metric<double> temperatureC;
    HealthState healthState = HealthState::Unknown;
    QString healthDetail;
    quint8 healthRawCriticalWarning = 0;
    quint8 percentageUsed = 0;       // 磨损信息，仅展示
    Metric<double> readBytesPerSec;
    Metric<double> writeBytesPerSec;
    std::vector<VolumeInfo> volumes;
};
```

**不变量**
1. 一个物理盘可包含多个卷；温度/健康/读写速度**只按物理盘统计一次**，绝不由卷重复累加。
2. 一个卷可能跨多个物理盘（动态/带区卷）：此时该卷不计入任何单盘的"已用容量"，只标记 `spansMultipleDisks = true` 并在卷列表中单独展示。
3. 物理盘"已用容量" = 仅统计**完全属于该盘**的卷之和；无法归属则不显示合计（避免编造）。

### 8.2 接口

```cpp
class IStorageProvider {
public:
    virtual ~IStorageProvider() = default;
    virtual bool initialize(QString *error) = 0;
    virtual void sample(std::vector<PhysicalDiskInfo> &out) = 0;
    virtual QString name() const = 0;
};

class INetworkProvider {
public:
    virtual ~INetworkProvider() = default;
    virtual bool initialize(QString *error) = 0;
    virtual void sample(std::vector<NetworkInfo> &out) = 0;  // 内部维护会话累计
    virtual QString name() const = 0;
};
```

实现位于 `pulse_platform`（Win32 / PDH / IP Helper）；接口声明在 `pulse_core`；装配在 `app`。

### 8.3 采样周期

| 数据 | 周期 | 说明 |
|---|---|---|
| 磁盘清单 / 型号 / 类型 / 容量 | **仅初始化** | 设备热插拔时可触发一次重扫（Phase 4 暂不做） |
| 磁盘温度 | **3–5 s** | NVMe SMART 查询 |
| 磁盘健康 | **10–30 s** | 与温度解耦，避免频繁 IOCTL |
| 磁盘读写速度 | 1 s（现有采样） | PDH |
| 网络速率 / 会话累计 | 1 s（现有采样） | IP Helper |
| 卷容量变化 | 30 s 或按需 | `GetDiskFreeSpaceEx` 开销小，可放宽 |

实现上通过"计数器节流"：每个采样器记住上次执行时间，未到期直接复用上次结果（状态标 `Stale` 或保持 `Available`，需在编码时确定）。

---

## 9. 兼容性与降级

| 设备类型 | 型号 | 类型 | 容量 | 读写 | 温度 | 健康 |
|---|---|---|---|---|---|---|
| NVMe SSD（本机已验证） | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| SATA SSD / HDD | ✅ | ✅（SeekPenalty，待实机验证） | ✅ | ✅ | 取决于 SMART 权限 | 取决于 SMART 权限 |
| USB 硬盘盒 | ✅ | 视桥接芯片 | ✅ | ✅ | 取决于桥接是否透传协议 | 同左 |
| RAID 控制器后 | 可能为虚拟盘 | 视控制器 | ✅ | ✅ | 通常不可用 | 通常不可用 |
| 虚拟磁盘 / VHD | ✅ | Unknown | ✅ | ✅ | 不可用 | 不可用 |

**原则**：以上"取决于/通常不可用"均为**预期**，实现时必须实际查询后按结果决定，不得按 `BusType` 预先判死。

### 9.1 失败原因码

```cpp
enum class UnavailableReason {
    Unsupported,        // 设备/驱动不支持该查询
    AccessDenied,       // 需要管理员（未提权）
    DeviceNotPresent,   // 设备已移除 / 打开失败
    QueryFailed,        // IOCTL 返回其它错误
};
```

`Metric.detail` 记录具体错误码与原始 Win32 错误值（如 `AccessDenied (5)`）。

### 9.2 降级表现

| 情况 | 表现 |
|---|---|
| 非 NVMe 且 SMART 被拒 | 温度/健康 `N/A` + `AccessDenied`，其余指标正常 |
| 查询返回不支持 | 该指标 `N/A` + `Unsupported` |
| 温度值异常（≤0 或 >100 °C） | 视为无效 → `N/A`，不显示可疑数字 |
| PDH 实例缺失 | 读写速度 `N/A`，其它照常 |
| 网络接口消失 | 从活跃集合移除，累计不并入其它接口 |

---

## 10. 测试计划与验收

**单元测试（纯函数）**
- NVMe SMART 日志页解析：温度 / Critical Warning / Percentage Used；非法 Kelvin → 无效。
- Critical Warning 位 → `HealthState` 映射（含多位取最严重）。
- PDH 实例名 `0 d:` / `1 c:` / `2 ` / `_total` → 盘号解析。
- 网络增量：正常、回绕、接口消失、新接口、长间隔丢弃。
- 会话累计：多轮后等于正增量之和。

**真机验证**
- 本机 2 块 NVMe：温度、健康、容量、读写速度均与 `Get-PhysicalDisk` / 任务管理器对照。
- 网络：下载时 WLAN 速率上升；断开网卡不崩溃、累计不跳变。

**验收标准**
1. 两块 NVMe 温度与健康状态正确，且**非管理员**运行。
2. SATA 设备若无法读取：显示 `N/A` 且原因码正确，不崩溃、不伪造。
3. 读写速度与任务管理器同量级。
4. 网络会话累计单调不减（接口重置除外）。
5. Debug / Release 0 warning，`ctest` 全绿。

---

## 11. 尚未验证 / 待确认

| 项 | 状态 |
|---|---|
| SATA SSD / HDD 温度与 SMART | **未实机验证**（本机无设备），实现后标记为"已实现未验证" |
| USB 硬盘盒透传 | 未验证（无设备） |
| RAID 控制器 | 未验证（无设备） |
| `IOCTL_STORAGE_PROTOCOL_COMMAND` 路径 | 未验证，暂不采用 |
| 卷跨盘场景 | 未验证（本机无跨盘卷），按 §8.1 不变量实现 |
| 采样节流后的状态标注（`Stale` 还是沿用 `Available`） | 编码前确认 |
| 具体字段命名（`PhysicalDiskInfo` / `VolumeInfo`） | 编码前结合现有 `SystemSnapshot` 确认 |
