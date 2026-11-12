# Phase 4 实施计划：Storage & Network

> 依据 `docs/DEVELOPMENT.md §6`。本文件为**调研与规划**，不含业务代码。
> 调研环境：Windows 10/11 x64、**非管理员**会话、MinGW GCC 13.1.0；探测程序为临时工程（`D:\PulseProbe`），未进入仓库。

## 0. 已确定的前置决策（不再讨论）

1. SMART **默认不提权**，不弹 UAC。
2. 普通权限能读到什么就读什么，读不到显示 `N/A`。
3. 磁盘读写速度优先 PDH `PhysicalDisk`。
4. 型号 / 类型 / 容量优先 Windows 原生接口。
5. 网络实时速率使用 PDH 或 IP Helper。
6. 网络累计流量 = **Pulse 本程序会话累计**（上传 / 下载分别统计）。
7. 会话累计按采样间隔积分，需处理网卡重置、接口消失、计数器回绕。

---

## 1. Storage 页面最终功能清单

| 指标 | 来源 | 本机状态 |
|---|---|---|
| 磁盘数量 / 编号 | `\\.\PhysicalDriveN` 枚举 | ✅ 2 块 |
| 型号 | `IOCTL_STORAGE_QUERY_PROPERTY` → `StorageDeviceProperty` | ✅ |
| 磁盘类型 | `BusType` + `MediaType` | ✅ NVMe SSD |
| 总容量 | `IOCTL_DISK_GET_LENGTH_INFO` 或 `Get-PhysicalDisk.Size` | ✅ |
| 已用 / 可用 | 卷映射 + `GetDiskFreeSpaceEx` | ✅ |
| 实时读写速度 | PDH `PhysicalDisk(<index> ...)` | ✅ |
| **温度** | NVMe SMART/Health log（协议专用查询） | ✅ 50 °C / 43 °C |
| **健康状态** | NVMe `Critical Warning`（主）+ `Percentage Used` | ✅ 0x00 / 1% / 5% |

不做：完整 SMART 属性表、SSD 寿命曲线、坏道扫描、分区管理。

---

## 2. 磁盘温度读取方案对比

| 方案 | 适用设备 | 权限 | 本机实测 | 结论 |
|---|---|---|---|---|
| `IOCTL_STORAGE_QUERY_PROPERTY` + `StorageDeviceProtocolSpecificProperty`（NVMe SMART log 0x02） | NVMe | **普通权限可用** | ✅ 两块盘均返回 `43/50 °C` | **推荐（NVMe）** |
| `IOCTL_STORAGE_PROTOCOL_COMMAND`（NVMe 直通命令） | NVMe | 通常需要管理员 | ⏳ 未验证（未采用） | 备选，不首选 |
| `IOCTL_SMART_RECEIVE_DRIVE_DATA`（ATA SMART） | SATA / PATA | 需要管理员 | ❌ `ACCESS_DENIED(5)` | SATA 默认 `N/A` |
| `Get-StorageReliabilityCounter`（PowerShell / CIM） | 全部 | 需要管理员 | ❌ 非管理员报"CIM 资源不可访问" | 不采用（UI 进程不提权） |
| WMI `MSStorageDriver_ATAPISmartData` | SATA | 需要管理员 | ⏳ 未验证 | 不采用 |

**关键发现**：NVMe 温度在**非管理员**下可读，且不依赖 WMI / 第三方库；SATA 走 ATA SMART 在当前权限下被拒。

NVMe SMART/Health 返回结构：`STORAGE_PROTOCOL_DATA_DESCRIPTOR`（`Version` 4B + `Size` 4B + `STORAGE_PROTOCOL_SPECIFIC_DATA`），日志页在 `8 + ProtocolDataOffset` 处。

日志页字段（本机实测解析正确）：`[0]` Critical Warning、`[1..2]` 复合温度（Kelvin）、`[5]` Percentage Used。

---

## 3. 磁盘健康状态读取方案对比

| 方案 | 数据 | 权限 | 本机实测 | 结论 |
|---|---|---|---|---|
| NVMe `Critical Warning` 字节 | 0x00 正常 / 位标志异常 | 普通权限 | ✅ `0x00`（两盘） | **推荐主依据** |
| NVMe `Percentage Used` | 寿命消耗 0–100% | 普通权限 | ✅ 1% / 5% | 辅助展示（磨损度） |
| `Get-PhysicalDisk.HealthStatus`（CIM） | Healthy / Warning / Unhealthy | 普通权限可读 | ✅ 两盘 Healthy | **可选回退**（需 WMI COM，实现成本高） |
| SATA SMART 属性 0xC2 / 0x05 等 | 温度 / 重映射扇区 | 需要管理员 | ❌ | 默认 `N/A` |

**健康状态映射（建议）**

| NVMe Critical Warning | 显示 |
|---|---|
| `0x00` | 正常 |
| 非 0（任一 bit） | 警告 |
| 读取失败 / 非 NVMe | 不可用（`N/A`） |

明确**不**用温度推导健康状态；不用 `Percentage Used` 直接判定"异常"（它只表示磨损进度）。

---

## 4. 本机实际探测结果

环境：`Administrator: False`。

| 探测项 | 结果 |
|---|---|
| `Win32_DiskDrive` | 2 盘：`ZHITAI TiPlus5000 1TB`(953.9 GB, Index 0)、`PCIe SSD`(476.9 GB, Index 1) |
| `Get-PhysicalDisk` | ✅ `MediaType=SSD`、`BusType=NVMe`、`HealthStatus=Healthy`、容量可用 |
| `IOCTL_STORAGE_QUERY_PROPERTY`(DeviceProperty) | ✅ `busType=17`(NVMe)、`product` 正确 |
| `IOCTL_STORAGE_QUERY_PROPERTY`(ProtocolSpecific, NVMe SMART) | ✅ 盘 0：50 °C / cw=0x00 / used=1%；盘 1：43 °C / cw=0x00 / used=5% |
| `IOCTL_SMART_RECEIVE_DRIVE_DATA` | ❌ `ACCESS_DENIED(5)`（NVMe 上本就不适用；SATA 无法在本机验证） |
| `Get-StorageReliabilityCounter` | ❌ 非管理员被拒 |
| PDH `\PhysicalDisk(*)\Disk Read Bytes/sec` | ✅ 实例 `0 d:`、`1 c:`、`_total` |
| 盘符映射 | ✅ 盘 0 → `D:`（953.9 GB，可用 100.9 GB）；盘 1 → `C:`（444.3 GB，可用 232.5 GB） |
| PDH `\Network Interface(*)` | ✅ 实例名为适配器 **描述**（小写），如 `realtek 8821ce wireless lan 802.11ac pci-e nic` |
| `Get-NetAdapterStatistics` | ✅ WLAN 累计 `3,400,738,423` 收 / `459,145,811` 发 |
| 网卡数量 | 12 个，其中大量虚拟网卡（VMware ×5、TAP ×3、Radmin、Bluetooth） |

**未能在本机验证**（标记为待验证）：
- SATA SSD / HDD 的温度与 SMART（本机无此类设备）。
- USB 硬盘盒、RAID 控制器后的透传能力（无设备）。
- `IOCTL_STORAGE_PROTOCOL_COMMAND` 直通路径。

---

## 5. 磁盘型号、类型、容量获取方案

| 项 | 方案 | 备注 |
|---|---|---|
| 型号 | `IOCTL_STORAGE_QUERY_PROPERTY` → `STORAGE_DEVICE_DESCRIPTOR.ProductIdOffset` | 无 WMI 依赖；本机实测正确 |
| 总线类型 | 同上 `BusType`（17=NVMe、11=SATA、7=USB、8=RAID） | 决定后续温度/健康走哪条路径 |
| 介质类型 | SSD/HDD 判定：NVMe ⇒ SSD；SATA 需 `ATA IDENTIFY`(需管理员) 或 `Get-PhysicalDisk.MediaType` | **待定**，见 §12 决策 1 |
| 总容量 | `IOCTL_DISK_GET_LENGTH_INFO` | 无需管理员 |
| 已用/可用 | 枚举卷 → `IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS` 关联物理盘 → `GetDiskFreeSpaceEx` | 纯 Win32，无 WMI |

---

## 6. 磁盘实时读写速度获取方案

- 计数器：`\PhysicalDisk(<instance>)\Disk Read Bytes/sec` / `Disk Write Bytes/sec`。
- **实例名格式**：`<PhysicalDrive 编号> <盘符列表>`，如 `0 d:`、`1 c:`。
- 关联方案：取实例名首个空格前的整数，即 `PhysicalDriveN` 的 N，与 IOCTL 枚举出的盘号直接对应；`_Total` 忽略。
- 首次采样为 0：与 PDH 其它比率计数器一致，**丢弃第一帧**。
- 未分配盘符的磁盘实例名可能形如 `2 `（无盘符），仍可按前缀匹配盘号。

---

## 7. Network 页面技术方案

| 指标 | 方案 | 说明 |
|---|---|---|
| 适配器列表 | IP Helper `GetIfTable2` | 给出 `ifIndex`、描述、类型、速率、收发字节 |
| 实时速率 | 相邻两次采样的字节差 / 时间差 | 与 PDH 同源但无需匹配实例名 |
| 会话累计 | 累加每次采样的正增量 | 满足"本程序会话累计"决策 |
| 连接状态 | `OperationalStatus == IfOperStatusUp` | |
| 链路速率 | `TransmitLinkSpeed` / `ReceiveLinkSpeed` | |

**网卡过滤**（本机 12 个适配器，多数是虚拟设备）：

- 排除：`IF_TYPE_SOFTWARE_LOOPBACK`、隧道类（TAP / VPN）、`OperationalStatus != Up`。
- 建议：只统计"物理网卡"（以太网 / 802.11），并且**默认只展示状态为 Up 的**；虚拟网卡在详情页折叠或标灰。

**计数器回绕 / 接口消失**：
- `GetIfTable2` 的 `InOctets` 为 64 位，实际不会回绕；但仍按"当前 < 上次"判为重置，丢弃该次增量。
- 接口消失（ifIndex 不再出现）→ 从统计中移除，其历史累计**不并入**其它接口。
- 新接口出现 → 从 0 开始累计，不追溯。

---

## 8. 推荐技术架构、数据结构与接口

```text
core/provider/IStorageProvider.h   core/provider/INetworkProvider.h
            ▲                                   ▲
            │ 实现                              │ 实现
platform/win/StorageProvider      platform/win/NetworkProvider
   ├─ 枚举 \\.\PhysicalDriveN          └─ GetIfTable2 + 会话累计
   ├─ IOCTL: DeviceProperty / NVMe SMART
   ├─ 卷映射 + GetDiskFreeSpaceEx
   └─ PDH PhysicalDisk 读写速度
```

**接口（建议，Phase 4 编码时确认）**

```cpp
class IStorageProvider {
public:
    virtual ~IStorageProvider() = default;
    virtual bool initialize(QString *error) = 0;
    virtual void sample(std::vector<StorageInfo> &out) = 0;
    virtual QString name() const = 0;
};

class INetworkProvider {
public:
    virtual ~INetworkProvider() = default;
    virtual bool initialize(QString *error) = 0;
    virtual void sample(std::vector<NetworkInfo> &out) = 0;   // 内部维护会话累计
    virtual QString name() const = 0;
};
```

**数据结构变更（需要你批准）**

`StorageInfo` 现有字段已覆盖型号/类型/容量/读写/温度，但**缺少健康状态枚举**：

```cpp
enum class HealthState { Unknown, Good, Warning, Critical };
// 新增字段：HealthState healthState = HealthState::Unknown;
//          QString healthDetail;      // 如 "NVMe critical warning 0x00"
```

同时 `NetworkInfo.totalRxBytes/totalTxBytes` 复用为**会话累计**，需在 `detail` 中标注"本程序会话"。

---

## 9. 兼容性说明（硬盘类型 / 设备）

| 设备类型 | 型号 | 容量 | 读写速度 | 温度 | 健康 |
|---|---|---|---|---|---|
| NVMe SSD（本机已验证） | ✅ | ✅ | ✅ | ✅ 非管理员 | ✅ 非管理员 |
| SATA SSD | ✅ | ✅ | ✅ | ⏳ 待验证（预计需管理员 → N/A） | ⏳ 待验证 |
| SATA HDD | ✅ | ✅ | ✅ | ⏳ 同上 | ⏳ 同上 |
| USB 硬盘盒 | ✅ | ✅ | ✅ | ⏳ 取决于桥接芯片是否透传 NVMe/ATA | ⏳ |
| RAID 控制器后 | ⚠️ 可能只看到虚拟盘 | ✅ | ✅ | ❌ 通常不可用 | ❌ |
| 虚拟磁盘 / VHD | ✅ | ✅ | ✅ | ❌ | ❌ |

---

## 10. 降级策略

| 情况 | 表现 |
|---|---|
| 非 NVMe（SATA/HDD） | 温度、健康显示 `N/A`，`detail = "SATA SMART needs admin (not elevated)"` |
| IOCTL 返回 `ERROR_ACCESS_DENIED` | `N/A` + 原因"需要管理员"；**不弹 UAC** |
| IOCTL 不支持（老系统/虚拟盘） | `N/A` + 原因"设备不支持" |
| 温度值异常（0 或 > 100 °C） | 视为无效 → `N/A`，不显示可疑数字 |
| PDH 实例缺失 | 读写速度 `N/A`，其它指标照常 |
| 网络接口消失 | 从列表移除，会话累计不并入其它接口 |

---

## 11. 测试计划与验收标准

**单元测试**

- NVMe SMART 日志页解析（纯函数）：给定 512 字节样本 → 温度/警告/磨损；越界与非法 Kelvin 值 → 无效。
- PDH 实例名解析：`0 d:` / `1 c:` / `2 ` / `_total` → 盘号。
- 网络增量计算：正常增量、计数器回绕（当前 < 上次）、接口消失、新接口出现。
- 会话累计：多轮采样后等于各轮正增量之和。

**集成 / 真机验证**

- 本机 2 块 NVMe：温度、健康、容量、读写速度四项均有值且与 `Get-PhysicalDisk` 对照。
- 与任务管理器"性能 → 磁盘"对照读写速度量级。
- 网络：下载大文件时 WLAN 速率上升，断开网卡后不崩溃且累计不跳变。

**验收标准**

1. 两块 NVMe 温度、健康状态均正确显示，且**非管理员**运行。
2. SATA 设备上不崩溃，温度/健康显示 `N/A` 且有原因（本机无法验证 → 需你提供设备或接受待验证）。
3. 读写速度与任务管理器同量级。
4. 网络速率刷新稳定；会话累计单调不减（除接口重置）。
5. Debug / Release 0 warning，`ctest` 全绿。

---

## 12. 需要你决策的问题

1. **介质类型（SSD/HDD）判定**：NVMe 可直接判 SSD；SATA 盘不读 ATA IDENTIFY 就无法区分 SSD/HDD。是否接受"SATA 盘类型显示 `未知`"？还是允许调用 `Get-PhysicalDisk`（WMI COM，非管理员可读）来补？
2. **健康状态字段**：是否允许给 `StorageInfo` 增加 `HealthState` 枚举（数据契约变更）？
3. **USB / RAID / 虚拟盘**：是否接受"温度/健康 `N/A`"，且详情页注明原因？
4. **网络统计范围**：只统计物理网卡（以太网 / 802.11，状态 Up），虚拟网卡（VMware / TAP / Radmin）是否要在列表里标灰但不计入合计？
5. **SATA 验证**：本机无 SATA/HDD 设备，相关路径会停留在"已实现但未验证"。是否接受，或你提供设备后再验收？
