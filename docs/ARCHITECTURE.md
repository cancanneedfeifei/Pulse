# Pulse 架构设计

> 本文描述 Pulse 的系统结构、模块职责、数据流与线程模型。
> 开发规则与禁止事项见 [AGENTS.md](../AGENTS.md)；产品范围见 [PROJECT.md](PROJECT.md)。
> 状态：**Phase 0 设计基线**。任何结构性变更需先更新本文档。

---

## 1. 设计目标与原则

| 目标 | 具体要求 |
|---|---|
| 单一采集源 | 全应用只有一条采样链路，任何 UI 组件都不得自行采集 |
| 采集与呈现解耦 | `pulse_ui` 只消费快照，不知道数据来自 PDH、DXGI 还是 NVML |
| 不阻塞界面 | 采样在独立线程，UI 线程不做任何硬件 I/O |
| 数据必须真实 | 不可用即 `N/A`，绝不填充假值 |
| 原生优先 | 优先文档化的 Windows API；未文档化 API 必须登记理由 |
| 可降级 | 任何传感器/驱动/权限缺失只影响对应指标，不使应用崩溃或卡死 |
| 适度 | 不引入数据库、网络、插件系统、DI 容器、事件总线 |

**反面清单（明确不做）**：微内核式插件框架、通用反射/序列化层、跨平台抽象层、每个传感器一个线程、每个页面一个采集器、全局可变单例。

---

## 2. 分层总览

```text
┌───────────────────────────────────────────────────────────────┐
│  app          进程入口 / 装配 / 生命周期                        │
├───────────────────────────────────────────────────────────────┤
│  ui           MainWindow · Sidebar · Pages · Widgets · Theme   │
│               （只读快照，只发用户意图）                          │
├───────────────────────────────────────────────────────────────┤
│  core         Metric<T> · SystemSnapshot · MonitorService      │
│               采样调度 · SeriesRing · 格式化                     │
├───────────────────────────────┬───────────────────────────────┤
│  platform                     │  hardware                      │
│  PDH / DXGI / IP Helper /     │  NVML / ADLX / IGCL            │
│  GlobalMemoryStatusEx / ...   │  （运行时动态加载，可缺失）        │
├───────────────────────────────┴───────────────────────────────┤
│  Windows 10/11 x64（内核、驱动、WMI、性能计数器）                 │
└───────────────────────────────────────────────────────────────┘
```

数据只能**自下而上**流动；控制（启动/停止/改周期）只能**自上而下**经 `core` 的接口下发。

---

## 3. 构建目标与依赖矩阵

| 目标 | 类型 | 链接 | 产物 |
|---|---|---|---|
| `pulse_core` | STATIC | `Qt6::Core` | `libpulse_core.a` |
| `pulse_platform` | STATIC | `pulse_core`, `Qt6::Core`, Win32 SDK | `libpulse_platform.a` |
| `pulse_hardware` | STATIC | `pulse_core`, `Qt6::Core` | `libpulse_hardware.a` |
| `pulse_ui` | STATIC | `pulse_core`, `Qt6::Widgets`, `Qt6::Gui` | `libpulse_ui.a` |
| `pulse` | EXECUTABLE | 以上全部 | `bin/Pulse.exe` |
| `tst_*` | EXECUTABLE | `pulse_core`(+`pulse_platform` 视需要), `Qt6::Test` | `bin/tests/` |

> **Phase 1A 只创建 `pulse_ui` 与 `pulse`**（产物 `Pulse.exe`）。`pulse_core` / `pulse_platform` / `pulse_hardware` 与测试目标在各自具备真实源码的阶段创建，不建立空目标。
> 构建产物输出位置在 Phase 1A 时确定：源码路径含中文时 moc 无法写入，构建目录须为纯 ASCII 路径（见 AGENTS §3.1）。

**合法依赖（✔ 允许 / ✘ 禁止）**

| 从 ↓ / 到 → | core | platform | hardware | ui |
|---|---|---|---|---|
| **core** | — | ✘ | ✘ | ✘ |
| **platform** | ✔ | — | ✘ | ✘ |
| **hardware** | ✔ | ✘ | — | ✘ |
| **ui** | ✔ | ✘ | ✘ | — |
| **app** | ✔ | ✔ | ✔ | ✔ |

违反此矩阵的 include 或 link 视为架构缺陷，必须在 Code Review（或自查）中驳回。

---

## 4. 目录结构

```text
Pulse/
├── CMakeLists.txt
├── CMakePresets.json
├── cmake/
│   └── PulseToolchainCheck.cmake      # 编译器/版本校验，MSVC 直接 FATAL_ERROR
├── docs/
├── resources/
│   ├── pulse.qrc
│   ├── qss/pulse.qss
│   ├── icons/*.svg
│   └── fonts/*.ttf
├── src/
│   ├── main.cpp                       # 只调用 pulse::app::run()
│   ├── app/
│   │   ├── Application.{h,cpp}        # QApplication、主题、日志、装配
│   │   └── ProviderFactory.{h,cpp}    # 唯一知道具体实现的地方
│   ├── core/
│   │   ├── model/
│   │   │   ├── DataStatus.h           # DataStatus 五态 + Metric<T>
│   │   │   ├── SystemSnapshot.h       # CpuInfo/GpuInfo/MemoryInfo/PhysicalDiskInfo/VolumeInfo/...
│   │   │   └── SystemSnapshot.h       # 一次完整的系统状态快照
│   │   ├── provider/
│   │   │   ├── ICpuProvider.h         # 各域采集接口（纯虚）
│   │   │   ├── IGpuProvider.h
│   │   │   ├── IMemoryProvider.h
│   │   │   ├── IStorageProvider.h
│   │   │   ├── INetworkProvider.h
│   │   │   └── IPowerProvider.h
│   │   ├── monitor/
│   │   │   ├── MonitorService.{h,cpp} # UI 侧门面：start/stop/信号
│   │   │   ├── SamplerWorker.{h,cpp}  # 工作线程内：定时、调用 provider、组装快照
│   │   │   └── ProviderSet.h          # 一组 provider 的聚合体（值语义传递）
│   │   ├── store/
│   │   │   ├── SeriesRing.{h,cpp}     # 定长环形缓冲
│   │   │   └── SnapshotStore.{h,cpp}  # 当前快照 + 各指标历史序列（Core 缓存）
│   │   └── format/
│   │       └── Units.{h,cpp}          # 字节/速率/温度/百分比格式化，N/A 渲染
│   ├── platform/
│   │   ├── win/
│   │   │   ├── WinHandle.h            # RAII：HANDLE/HKEY/PDH_HQUERY
│   │   │   ├── SystemInfoWin.{h,cpp}
│   │   │   ├── CpuProviderWin.{h,cpp}
│   │   │   ├── MemoryProviderWin.{h,cpp}
│   │   │   ├── GpuProviderWin.{h,cpp}
│   │   │   ├── StorageProviderWin.{h,cpp}
│   │   │   ├── NetworkProviderWin.{h,cpp}
│   │   │   └── PowerProviderWin.{h,cpp}
│   │   └── PlatformFactory.{h,cpp}    # 返回 core 接口的实现集合
│   ├── hardware/
│   │   ├── SensorBackend.h            # 厂商后端统一接口
│   │   ├── BackendRegistry.{h,cpp}    # 探测顺序与优先级
│   │   ├── nvidia/NvmlBackend.{h,cpp}
│   │   ├── amd/AdlxBackend.{h,cpp}
│   │   └── intel/IgclBackend.{h,cpp}
│   └── ui/
│       ├── mainwindow/
│       │   ├── MainWindow.{h,cpp}     # 顶部栏 + 侧栏 + QStackedWidget
│       │   ├── TopBar.{h,cpp}
│       │   └── SideNav.{h,cpp}
│       ├── pages/
│       │   ├── OverviewPage.{h,cpp}
│       │   ├── CpuPage.{h,cpp}
│       │   ├── GpuPage.{h,cpp}
│       │   ├── MemoryPage.{h,cpp}
│       │   ├── StoragePage.{h,cpp}
│       │   ├── NetworkPage.{h,cpp}
│       │   ├── PowerPage.{h,cpp}
│       │   └── SettingsPage.{h,cpp}
│       ├── widgets/
│       │   ├── MetricCard.{h,cpp}     # 标题 + 大数值 + 单位 + N/A
│       │   ├── SparklineChart.{h,cpp} # QPainter 折线，断线处理
│       │   ├── BarMeter.{h,cpp}       # 横向占用条
│       │   ├── GaugeRing.{h,cpp}      # 环形仪表（适度使用）
│       │   └── SectionPanel.{h,cpp}   # 统一表面/边框/内边距
│       └── theme/
│           ├── Theme.{h,cpp}          # 颜色/间距/字号 token + QSS 加载替换
│           └── Fonts.{h,cpp}          # 等宽数字字体回退链
├── tests/
│   ├── CMakeLists.txt
│   ├── tst_metric.cpp
│   ├── tst_seriesring.cpp
│   ├── tst_units.cpp
│   ├── tst_monitor.cpp                # 用 Fake providers 验证调度与信号
│   └── fakes/FakeProviders.h
└── (构建输出在 out/build/<preset>/，不进版本库)
```

> 以上为**目标形态**。当前仓库只有文档，尚无代码。
> **Phase 1A 创建**：构建文件（`CMakeLists.txt`、`CMakePresets.json`、`cmake/`）、`src/main.cpp`、`app/`、`ui/mainwindow/`；其余目录先建空目录占位，不铺空文件。
> **Phase 1B 创建**：`ui/{pages,widgets,theme}`、`resources/`，以及 `core/model`（数据结构，用于占位展示）。
> **Phase 1 全程不创建**：`platform/`、`hardware/`、`core/provider`、`core/monitor`（不接真实数据、不起采集线程）。

---

## 5. 模块职责

### 5.1 `core`

- 定义数据契约：`DataStatus`、`Metric<T>`、各硬件 `*Info` 结构、`SystemSnapshot`。
- 定义采集接口 `I*Provider`（纯虚 + 虚析构），不关心实现。
- 调度：`SamplerWorker` 在工作线程中按固定节拍调用 provider，组装快照。
- 缓存：`SnapshotStore` 持有"当前快照 + 各指标历史序列"，是 **UI 的唯一数据源**（见 §7）。
- 历史：`SeriesRing` 定长环形缓冲（容量与窗口见 §9）。
- 格式化：`Units` 负责 `1.23 GB`、`128.4 MB/s`、`--` 等呈现文本；**N/A 文案在此统一生成**。
- 约束：不 include `<windows.h>`，不链接 Widgets，不读写注册表，不做 I/O。

### 5.2 `platform`

- 每个域一个 provider，实现 `core` 接口；头文件只暴露 Qt 与 core 类型。
- 内部持有 PDH 查询句柄、COM/DXGI 对象等，用 RAII 包装；析构时全部释放。
- 负责"能力探测"：初始化时判断该指标在本机是否可用，之后 `sample()` 只做廉价读取。
- 不聚合、不格式化、不缓存历史。

### 5.3 `hardware`

- `SensorBackend` 接口：`probe()` → 能力集 + 设备列表；`read()` → 温度/功耗/风扇/显存等厂商独占数据。
- 动态加载：`LoadLibraryW(L"nvml.dll")` / `amdadlx64.dll` / `ControlLib.dll`，`GetProcAddress` 取符号表，缺 DLL 或缺符号即视为不支持（不报错弹窗，只记日志 + N/A）。
- 探测只在慢速通道做一次；结果缓存为能力集。
- **补充而非替代**：厂商后端只补充 platform 拿不到的指标（温度、功耗、风扇、显存温度），不重复实现占用率。

### 5.4 `ui`

- `MainWindow` 负责顶部栏 + 侧栏 + 内容区（`QStackedWidget`），不持有任何 provider。
- 页面从 `core::SnapshotStore` **只读**取当前快照与历史序列；UI 不缓存第二份数据，更不自行采集。
- `TrayController` 与 `TaskbarMonitor` 只消费 `SnapshotStore::snapshotAppended` 已发布的快照，不访问硬件或采集服务。悬停温度卡片已移除；托盘菜单提供「任务栏监控」显隐。
- 托盘可用时主窗口关闭按钮隐藏窗口；托盘“退出 Pulse”先隐藏托盘资源，再请求应用退出，由既有 `aboutToQuit` 停止采样服务。
- 托盘温度只接受 `Available` / `Stale` 且带值的 Metric；`N/A` 表示无效/缺失数据，显式 `Stale` 或超过 3000 ms 的快照标注“已过期”。
- Overview 与详情页读取的是**同一份** `SystemSnapshot`，禁止各自维护采集逻辑。
- 页面只做布局与绑定；组件只做绘制与显示；没有业务判断分支以外的逻辑。
- 所有颜色/间距/字号来自 `Theme`；QSS 从资源加载，token 替换后应用到 `QApplication`。

### 5.5 `app`

- `main.cpp` → `pulse::app::run(argc, argv)`：设置 `QApplication` 元信息、高 DPI 策略（Qt6 默认已启用）、日志规则、加载字体、初始化 `ProviderFactory`、创建 `MonitorService` 与 `MainWindow`、进入事件循环。
- 唯一允许 `#include` 全部层头文件的位置。
- 顶层 `try/catch` 兜底：记录 `qCritical` 并显示错误对话框，不静默退出。

---

## 6. 数据模型

### 6.1 数据状态

统一用 `DataStatus` 描述"这个值现在能不能用"，共**五态**：

```cpp
namespace pulse::core {

enum class DataStatus {
    Loading,      // 正在初始化 / 首次采样尚未完成
    Available,    // 数据正常可用
    Unavailable,  // 当前硬件或传感器不支持
    Error,        // 采集失败
    Stale,        // 数据暂时没有更新，当前值可能已经过期
};

template <typename T>
struct Metric {
    std::optional<T> value;                 // 不可用时为空
    DataStatus status = DataStatus::Loading;
    QString detail;                         // 可选：原因说明，供 tooltip 使用

    bool isAvailable() const noexcept { return value.has_value(); }
};

} // namespace pulse::core
```

**不变式**

- `value.has_value()` ⇔ `status ∈ {Available, Stale}`。
- 只有 `Stale` 允许保留上一次有效值（表示"过期但曾经有效"），且必须标注过期；其余状态 `value` 必为空。
- `detail` 只承载原因文本（如 `"requires administrator"`），**不得**承载数值。
- 构造后不得修改 `value`；状态变更必须整体替换 `Metric`。

**状态判定规则**

| 场景 | status | detail 示例 |
|---|---|---|
| 首次采样未完成 / 驱动尚未就绪 | `Loading` | — |
| 硬件不存在（台式机无电池、无独显） | `Unavailable` | `"no battery present"` |
| 传感器/驱动不提供该指标 | `Unavailable` | `"driver does not expose temperature"` |
| 需要管理员权限或相关服务未启动 | `Unavailable` | `"requires administrator"` |
| 调用返回错误 / 超时 | `Error` | Win32 错误码 + 文本 |
| 超过 3 个采样周期未更新 | `Stale` | `"no update for 3s"` |

> 权限不足归入 `Unavailable` 而非 `Error`：它是**稳定的能力缺失**，若归为 `Error` 会导致状态在每次采样时反复跳动。需要区分时只改 `detail` 文本，不改枚举。
>
> **UI 规则**：非 `Available` 一律渲染 `N/A`；`Stale` 额外加过期标记（角标或降低不透明度），不得用旧值冒充实时值。

### 6.2 快照

```cpp
struct CpuInfo {
    QString modelName;                          // 型号
    quint32 physicalCores = 0;                  // 核心数
    quint32 logicalCores = 0;                   // 线程数
    Metric<double> usagePercent;                // 0..100
    Metric<double> currentClockMHz;             // 当前频率（口径见 §11）
    Metric<double> temperatureC;                // 多数设备为 Unavailable
    Metric<double> packagePowerW;               // 厂商/驱动支持时
    std::vector<Metric<double>> perCoreUsagePercent;  // 可选，按需展示
};

struct GpuInfo {
    QString name;
    QString vendor;                             // NVIDIA / AMD / Intel
    bool isPrimary = false;                     // 是否主 GPU（对应 Overview 卡片）
    Metric<quint64> vramTotalBytes;
    Metric<quint64> vramUsedBytes;              // 与 usagePercent 严格区分
    Metric<double>  usagePercent;
    Metric<double>  temperatureC;
    Metric<double>  coreClockMHz;
    Metric<double>  memoryClockMHz;
    Metric<double>  powerW;
    Metric<double>  fanPercent;
};

struct MemoryInfo {
    quint64 totalBytes = 0;
    Metric<quint64> usedBytes;
    Metric<quint64> availableBytes;
    Metric<double>  usagePercent;
    Metric<quint64> committedBytes;             // 可选补充
    Metric<quint64> cachedBytes;                // 可选补充（需未文档化 API）
};

enum class MediaKind { Unknown, Ssd, Hdd };
enum class HealthState { Unknown, Good, Warning, Critical };

struct DiskHealth {
    HealthState state = HealthState::Unknown;
    quint8 rawCriticalWarning = 0;              // 保留原始告警字节
    quint8 percentageUsed = 0;                  // 磨损信息（仅展示）
    QString detail;
};

struct PhysicalDiskInfo {                        // 温度/健康/读写只按物理盘统计一次
    int index = 0;                              // PhysicalDriveN
    QString model;
    QString busType;                            // NVMe / SATA / USB / RAID
    MediaKind media = MediaKind::Unknown;
    quint64 totalBytes = 0;
    Metric<double> temperatureC;
    qint64 temperatureSampledAtMs = 0;          // 上次成功采样（Stale 时 tooltip 用）
    DiskHealth health;
    qint64 healthSampledAtMs = 0;
    Metric<double> readBytesPerSec;
    Metric<double> writeBytesPerSec;
};

struct VolumeInfo {                              // 跨盘卷只存一份
    QString mountPoint;                         // "C:\"
    QString label;
    quint64 totalBytes = 0;
    quint64 freeBytes = 0;
    std::vector<int> diskIndices;               // 归属的物理盘（可能多个）
};

struct NetworkInfo {
    QString name;                               // 友好名
    QString type;                               // Ethernet / Wi-Fi / ...
    bool isUp = false;
    quint64 linkSpeedBps = 0;
    Metric<double>  rxBytesPerSec;
    Metric<double>  txBytesPerSec;
    Metric<quint64> totalRxBytes;
    Metric<quint64> totalTxBytes;
    // Wi-Fi 链路（有线网卡保持默认值）
    bool isWireless = false;
    QString ssid, radioType;                    // "802.11ac"
    quint32 channel = 0;
    WifiBand band = WifiBand::Unknown;          // 2.4G / 5G / 6G
    quint32 phyRxRateKbps = 0, phyTxRateKbps = 0;  // 协商速率，非实时吞吐
    quint32 signalQuality = 0;                  // 0..100
    bool bandPreferred = false;                 // 5G/6G
};

enum class ProxyMode { Disabled, Manual, AutoConfig };

// 连接状态：与网卡指标不同，系统代理是「系统级」状态，不由某个网卡决定。
struct ConnectivityInfo {
    ProxyMode proxyMode = ProxyMode::Disabled;
    QString proxyServer;                        // "127.0.0.1:7897"，AutoConfig 时为空
    bool proxyReachable = false;                // 系统代理端口 TCP 是否可连
    bool hasDefaultRoute = false;
    QString gatewayAddress;
    qint64 checkedAtMs = 0;                     // 0 = 尚未探测
};

enum class ChargeState { Unknown, Charging, Discharging, Full, NotCharging };

struct PowerInfo {
    bool isBatteryPresent = false;              // 台式机为 false
    bool isOnAcPower = true;
    ChargeState chargeState = ChargeState::Unknown;
    Metric<double>  batteryPercent;
    Metric<qint64>  secondsRemaining;
    Metric<double>  batteryPowerW;              // 支持时（放电为正）
    Metric<double>  batteryHealthPercent;       // 满充容量 / 设计容量（支持时）
};

struct SystemSnapshot {
    qint64 timestampMs = 0;                     // UTC ms since epoch
    CpuInfo cpu;
    std::vector<GpuInfo> gpus;                  // 多 GPU；主 GPU 标 isPrimary
    MemoryInfo memory;
    std::vector<PhysicalDiskInfo> physicalDisks;  // 物理盘列表
    std::vector<VolumeInfo> volumes;             // 逻辑卷列表（与物理盘解耦）
    std::vector<NetworkInfo> network;           // 网卡列表
    ConnectivityInfo connectivity;              // 系统代理 / 默认网关（系统级，非网卡级）
    PowerInfo power;
};
```

> **与示意代码的差异**：需求示意中 `gpu`/`storage`/`network` 是单实例，实际实现使用 `std::vector`，因为多 GPU、多盘、多网卡是常见场景。UI 默认展示 `isPrimary` 的 GPU、系统盘/汇总容量、以及策略确定的主网卡（策略见 §9 与待决策项）。**单实例语义由 UI 策略决定，不由数据模型强行限制。**

### 6.3 类型与单位约定

| 语义 | 类型 | 单位 | 说明 |
|---|---|---|---|
| 时间戳 | `qint64` | ms, UTC epoch | 快照时间用采样开始时刻，保证同一帧内所有指标时间一致 |
| 百分比 | `double` | 0–100 | 不用 0–1，避免展示层反复乘 100 |
| 字节 | `quint64` | byte | 格式化在 `Units` |
| 速率 | `double` | byte/s | 展示时再换算 KB/MB/GB |
| 频率 | `double` | MHz | 温度 `double`，°C |
| 功率 | `double` | W | |
| 文本 | `QString` | UTF-16 | 跨线程按值传递（隐式共享） |

- 结构体是**不可变值类型**：跨线程按值传递（`Q_DECLARE_METATYPE` + `qRegisterMetaType` 在 `app` 中注册）。
- 不使用 `QObject` 承载指标数据；不做全局可变状态。

---

## 7. 数据流

**逻辑数据流**（这是逻辑视图，不代表每个节点都必须是一个类）：

```text
Windows APIs / Hardware SDKs
             │
             ▼
     Hardware Collectors          ← platform 的 *ProviderWin、hardware 的 SensorBackend
             │
             ▼
      SystemSnapshot              ← 一次完整快照，纯值类型
             │
             ▼
       Core Scheduler             ← SamplerWorker（独立线程定时驱动）
             │
             ▼
         Core Cache               ← SnapshotStore：当前快照 + 环形历史
             │
       ┌─────┴─────┐
       ▼           ▼
   Overview    Detail Pages       ← 读同一份数据，不做二次采集
```

**线程视图**

```text
┌──────────── UI 线程 ─────────────┐        ┌──────── 采样线程 ────────┐
│  MainWindow ─▶ Page ─▶ Widget    │        │ QTimer(1s, Precise)      │
│       ▲                          │        │   │                      │
│       │ 只读（const 访问）          │        │   ▼                      │
│  SnapshotStore ◀── snapshotReady ◀┼────────┤ SamplerWorker            │
│   │ 当前快照 + SeriesRing          │        │   ├ CpuProviderWin       │
│   └──────▶ ChartWidget（自绘）      │        │   ├ MemoryProviderWin    │
│                                   │        │   ├ GpuProviderWin       │
│ 用户操作 ─▶ MonitorService.start() │        │   ├ ...                  │
│            /setInterval() ────────┼───────▶│   └ BackendRegistry(慢速) │
└───────────────────────────────────┘        └──────────────────────────┘
```

**时序（一次采样）**

1. 采样线程 `QTimer` 触发 → `SamplerWorker::tick()`。
2. 记录 `timestampMs`；依次调用各 provider 的 `sample()`，各自填充自己的结构体。
3. 组装 `SystemSnapshot`（纯值，栈上构造，无共享）。
4. `emit snapshotReady(std::move(snapshot))` → 跨线程队列投递到 UI 线程。
5. UI 线程 `SnapshotStore::update(...)`：更新当前值、追加历史点、把超时指标置为 `Stale` → 发 `snapshotUpdated(timestampMs)`。
6. 当前可见页面/组件按需刷新：只重绘自身（`update()`），不做全窗口重绘。

**刷新节奏**

- 采样：默认 1000 ms（Settings 可调 500–5000 ms），下一次 tick 生效。
- UI 重绘：由采样完成事件驱动，合并到同一次更新；除托盘悬停检测使用的 100 ms 光标轮询外，不额外起高频定时器。悬停轮询不触发硬件采集。慢速通道（10 s）只更新 `Stale` 无关的补充指标，不触发整页重绘。

**关键约束**：provider 的 `sample()` 不抛异常、不阻塞等待（不得在采样线程里 `WaitForSingleObject(INFINITE)`）、不操作 UI、不持有 UI 指针。

---

## 8. 线程模型

### 8.1 线程清单

| 线程 | 数量 | 职责 | 备注 |
|---|---|---|---|
| UI（主）线程 | 1 | 事件循环、Widgets、绘制 | 不做 I/O |
| 采样线程 | 1（Phase 2 起） | 定时采集 + 组装快照 | `QThread` + `SamplerWorker`（moveToThread）；Phase 1 不存在该线程 |
| 连接探测线程 | 1（P0 起） | 注册表读取 + 系统代理端口 TCP 测试（10 s 一次） | `QThread` + `ConnectivityWorker`；TCP 超时 200 ms，结果经 `MonitorService::setConnectivityInfo` 汇入下一帧快照 |
| 慢速采集线程 | 0 → 1（按需） | WMI / SMART / 厂商 SDK 首次探测 | 仅当某 provider 最坏耗时 > 50 ms 时启用 |
| 系统/驱动线程 | N | 不在我们控制内 | 不等待它们的回调 |

**为什么连接探测单独一条线程**：`connect()` 到本机代理端口在「代理软件未运行」时最长要等满超时（200 ms），而 `RegGetValueW` 也可能被安全软件拖慢；这类延迟不该进入 1 Hz 的采样节拍，否则快照会抖动。UI 仍只消费一种数据源（`SystemSnapshot.connectivity`），不直接读注册表。


### 8.2 通信规则

- 跨线程只有一种方式：`connect(..., Qt::QueuedConnection)` 传递值类型。
- 不使用 `QMutex` 保护指标数据（因为不共享）；若某 provider 内部必须加锁（如 PDH 句柄复用），锁范围限定在该 provider 内部且不得跨 `sample()` 边界持有。
- 逆向控制（改周期、暂停）：`MonitorService` 的方法通过 `QMetaObject::invokeMethod(worker, ..., Qt::QueuedConnection)` 投递到采样线程，**绝不直接调用**工作对象的方法。

### 8.3 启动与关闭序列

```text
start():  thread.start() ─▶ (finished→deleteLater) ─▶ invokeMethod(worker,"start",interval)
stop():   invokeMethod(worker,"stop")          // 停 QTimer
          thread.quit(); thread.wait(3000)     // 超时 → qCritical 记录，不 terminate
          // 析构：thread 与 worker 均通过 deleteLater/父子关系释放
```

- `MonitorService` 的析构函数必须保证线程已停止，否则出现 "QThread destroyed while running"。
- 应用退出顺序：`MainWindow` 关闭 → `MonitorService::stop()` → 保存设置（未来）→ `QApplication` 析构。

### 8.4 禁止

- `QThread::terminate()`、`QThread::sleep()` 在 UI 线程、`QApplication::processEvents()` 驱动循环。
- 在采样线程创建 `QWidget`、访问 `QPixmap`/字体度量等 GUI 资源。
- 用 `volatile bool` 做停止标志（用 `std::atomic_bool`）。
- 每个 provider 各开一个线程。

---

## 9. 采样调度与性能预算

| 项 | 默认值 | 允许范围 | 说明 |
|---|---|---|---|
| 采样周期 | 1000 ms | 500–5000 ms | Settings 可调，持久化在 Phase 2 之后接入 |
| 定时器类型 | `Qt::PreciseTimer` | — | 避免漂移；实际抖动 > 200 ms 时记录日志 |
| 单次 tick 预算 | ≤ 30 ms | — | 超预算就说明该 provider 应移入慢速通道 |
| 历史窗口 | 300 点（5 min @1s） | 固定 | 内存约 2.4 KB × 序列数，不落盘 |
| 慢速刷新 | 10 s | 5–60 s | 存储温度、厂商传感器、硬件清单 |
| 过期判定 | > 3 × 采样周期 | — | 超过即置 `Stale`，保留最后值并标注 |

**预热**：依赖差值计算的指标（CPU 使用率、磁盘/网络速率、GPU 引擎占用）第一次 tick 无有效基线，状态为 `Loading` → UI 显示 `N/A`；第二次 tick 起给出真实值。**禁止用 0 代替首帧。**

**速率计算**：`(current - previous) / dt`，`dt` 由快照时间戳差值计算，不用固定周期假设；`dt <= 0` 或计数器回绕（`current < previous`，如网卡重启）时该点判为 `Loading`（重新建立基线），不做负数修正。

---

## 10. 错误处理规范

### 10.1 分级

| 级别 | 场景 | 处理 |
|---|---|---|
| 指标级 | 某次读取失败、传感器不存在 | `Metric.status = Error / Unavailable`；UI 显示 `N/A` + tooltip；不打断其他指标 |
| 能力级 | 某 provider 初始化失败 | 记录一次 `qWarning`，该域全部指标标为 `Unavailable`；应用继续 |
| 应用级 | Qt 平台插件缺失、资源加载失败 | 记录 `qCritical`，弹一次错误对话框，退出码非 0 |
| 编程错误 | 断言失败、违反不变式 | `Q_ASSERT`（Debug）/ 记录 `qCritical` 后降级为 `Unavailable` |

### 10.2 规则

- 错误**必须被表达**，不允许静默丢弃：至少一条分类日志，并在 UI 上体现为 `N/A` 或状态点。
- 不使用异常传递采集错误（Win32 风格错误码 + `DataStatus` 已足够）；异常只用于内存分配等不可恢复情形，且不得越过线程入口。
- Win32 失败必须记录 `GetLastError()` 数值与符号名（`FormatMessageW` 转文本），不要只写"失败了"。
- COM/WMI 调用统一 `CoInitializeEx(COINIT_MULTITHREADED)` 在线程入口，配对 `CoUninitialize`。
- 日志分类：`pulse.core`、`pulse.platform`、`pulse.hardware`、`pulse.ui`、`pulse.app`；默认级别 Info，可用 `QT_LOGGING_RULES` 临时打开 debug。

### 10.3 UI 呈现

- `N/A` 使用 `secondaryText` 色，字号与数值一致（避免布局跳动）。
- 不可用指标仍占位显示标题，不隐藏卡片——用户需要知道"这里本该有数据"。
- 顶部栏显示采样状态点：绿色=正常、黄色=部分降级、红色=采样中断。

---

## 11. 平台适配层（Windows API 选型）

| 域 | 指标 | 首选 API | 备注 |
|---|---|---|---|
| CPU | 总占用 / 每核占用 | PDH `PdhAddEnglishCounterW`：`\Processor Information(*)\% Processor Utility`、`% Processor Time` | **必须用 English 版本**，否则中文系统上计数器名不匹配 |
| CPU | 当前频率 | `CallNtPowerInformation(ProcessorInformation, ...)` | 免管理员，文档化。**口径需在 P2 验证**（逻辑核频率的聚合方式），不得用基频/最大睿频冒充当前频率 |
| CPU | 型号/核数 | 注册表 `HARDWARE\DESCRIPTION\System\CentralProcessor\0`；`GetLogicalProcessorInformationEx` | 免管理员 |
| CPU | 温度（ACPI 热区） | PDH `\Thermal Zone Information(\_TZ.TZ0)\High Precision Temperature`，**无需管理员**；计数器不存在或读数越界 → `N/A` + 原因 | 语义是 **ACPI thermal zone**，不是 CPU 核心/封装温度，UI 必须标注来源；WMI `MSAcpi_ThermalZoneTemperature` 需管理员，不采用；厂商 SDK 属后续阶段 |
| Memory | 总量/可用/占用率 | `GlobalMemoryStatusEx` | 占用率 = `1 - avail/total` |
| Memory | 提交量/缓存 | `GetPerformanceInfo`；缓存/待机内存用 `NtQuerySystemInformation`（未文档化，需登记） | 未文档化 API 必须在此表登记 |
| GPU | 适配器列表/显存 | DXGI：`CreateDXGIFactory2` + `IDXGIFactory6::EnumAdapterByGpuPreference` | 优于已弃用的 `EnumDisplayDevices` |
| GPU | 占用率 | PDH `\GPU Engine(*)\Utilization Percentage`（Win10 1709+），按引擎累加 | 实例动态增减，需周期性重新展开通配符 |
| GPU | 型号/厂商/显存总量 | DXGI（`IDXGIFactory1` + `DXGI_ADAPTER_DESC1`），按 LUID 标识设备 | 不用 WMI 的 `AdapterRAM`（有 4 GB 截断问题） |
| GPU | 使用率 | PDH `\GPU Engine(*)\Utilization Percentage`，按 LUID 聚合：**同引擎跨进程求和 → 跨引擎取最大 → 封顶 100** | UI 标注 `PDH GPU ENGINE AGGREGATE`，语义非厂商原生利用率 |
| GPU | 显存占用 | PDH `\GPU Adapter Memory(<luid>)\Dedicated Usage` | 与 `nvidia-smi memory.used` 口径不同（前者仅专用显存提交量） |
| GPU | 温度/功耗/风扇/频率 | 仅厂商层：NVML（`LoadLibraryW` 动态加载 `nvml.dll`，缺失即 `N/A`） | 不用 WMI；无 NVIDIA 驱动时其它 GPU 能力照常 |
| Storage | 容量 | `GetLogicalDrives` + `GetDiskFreeSpaceExW` | |
| Storage | 读写速率/忙碌度 | PDH `\PhysicalDisk(*)\Disk Read Bytes/sec`、`% Disk Time` | |
| Storage | 介质类型 | `DeviceIoControl(IOCTL_STORAGE_QUERY_PROPERTY)` 读 `STORAGE_DEVICE_DESCRIPTOR`/`SeekPenalty` | 判断 NVMe/SATA/HDD |
| Storage | 温度/SMART | `IOCTL_SMART_RECEIVE_DRIVE_DATA` / `IOCTL_STORAGE_PROTOCOL_COMMAND` | 需管理员 + 驱动支持；失败即 `N/A`，**不弹 UAC** |
| Network | 接口列表/链路速率 | `GetIfTable2`、`GetAdaptersAddresses` | `MIB_IF_ROW2` 提供 64 位计数器 |
| Network | 速率 | 两次采样差值 / dt | 见 §9 |
| Network | Wi-Fi 信号 | 可选，`wlanapi` | Phase 4 之后按需评估 |
| Power | 交流/电池/电量 | `GetSystemPowerStatus` | 台式机 → 电池相关指标为 `Unavailable` |
| Power | CPU 功耗 | 仅厂商层/未文档化 MSR → 默认 `N/A` | 明确不做驱动，因此大概率长期 `N/A` |
| 系统 | 版本/构建号 | `RtlGetVersion`（勿用已弃用的 `GetVersionEx`） | |
| 系统 | 主机名 | `GetComputerNameExW` | |

**未文档化 API 登记表**（使用前必须在此登记用途与降级方案）

| API | 用途 | 风险 | 降级 |
|---|---|---|---|
| `NtQuerySystemInformation(SystemMemoryListInformation)` | 待机/缓存内存 | 结构随版本变化 | 只显示 `GlobalMemoryStatusEx` 可提供的值 |

**通用注意**

- PDH 查询句柄必须在**使用它的线程**中打开与关闭；首帧固定为无效（计数器需要两次采样）。
- 所有 `HANDLE`/`PDH_HQUERY`/`HKEY` 用 RAII 包装，禁止裸 `CloseHandle` 散落。
- 优先 `W` 后缀 API，内部统一 UTF-16，不经过 `toLocal8Bit()`。

---

## 12. 硬件厂商适配层

```cpp
namespace pulse::hardware {

struct Capability {
    bool temperature = false;
    bool power = false;
    bool fan = false;
    bool clocks = false;
};

class SensorBackend {
public:
    virtual ~SensorBackend() = default;
    virtual QString name() const = 0;
    virtual bool probe() = 0;                 // 只探测，不抛异常
    virtual Capability capability(int deviceIndex) const = 0;
    virtual void read(int deviceIndex, GpuSensorReadings &out) = 0;
};

} // namespace pulse::hardware
```

- 探测顺序固定：NVIDIA NVML → AMD ADLX → Intel IGCL；全部失败则所有厂商独占指标为 `N/A`（应用仍可用）。
- 库加载：`LoadLibraryW` 全路径优先（驱动目录），失败再按名称搜索；成功后 `GetProcAddress` 校验必需符号，缺失即整体放弃该后端。
- 版本兼容：ADLX 先用 `ADLXInitialize` 取得 `IADLXSystem`，再向 GPU 服务查询指标；NVML 优先 `nvmlInit_v2`；Intel 走 IGCL。符号名集中在各后端的符号表结构中，不散落。
- 禁止：随包分发厂商 DLL、链接期依赖、修改驱动、读写 MSR/PCI 配置空间、安装内核驱动。
- 失败降级必须对用户可见：`Settings` 页（Phase 3 之后）列出"已检测到的传感器后端"及其状态。

---

## 13. 历史数据与图表

- `SeriesRing`：定长 `std::vector<std::optional<double>>` + 时间戳环，容量 300；`push()` O(1)，`at(index)` 支持从新到旧遍历。
- 每个展示序列一份 ring（如 12 个核 → 12 份），按域惰性创建，页面不可见时不追加（节省内存与重绘）。**注意**：不可见时不采样历史会导致切页后曲线有空洞——因此默认策略是"始终追加、仅暂停重绘"，由 `SnapshotStore` 统一决定。
- 图表绘制：`QPainter` + `QPainterPath`；空值断开子路径；Y 轴固定 0–100（百分比）或自动量程（速率/温度），量程变化需平滑而非每帧跳动。
- 不做数据落盘、不做导出（明确非目标）。

---

## 14. 扩展指引

**新增一个指标**

1. 在对应 `*Metrics` 结构体加 `Metric<T>` 字段。
2. 在 provider 中实现采样与能力判定（不可用就留空 + 状态）。
3. 在 `Units` 加格式化函数与 `N/A` 文案。
4. 在页面加绑定（不新增采集逻辑）。
5. 补 `tst_units` / `tst_metric` 用例；更新本文档 §11 表。

**新增一个厂商后端**

1. 实现 `SensorBackend`，符号表集中在 `XxxSymbols`。
2. 在 `BackendRegistry` 注册探测顺序与优先级。
3. 只在慢速通道探测；记录 `qCInfo(pulse.hardware)`。
4. 更新本文档 §12 与设置页状态列表。

**新增一个页面**

1. 在 `ui/pages/` 新建页面类，仅布局 + 绑定。
2. 在 `MainWindow` 注册到 `QStackedWidget` 与 `SideNav`（顺序按产品确定，不得擅自插入新导航项）。
3. 样式只用 `Theme` token 与类选择器，不写内联 QSS。

---

## 15. 风险与待验证项

| 风险 | 影响 | 缓解 |
|---|---|---|
| PDH 计数器名本地化 | 中文系统上按英文名添加失败 | 只用 `PdhAddEnglishCounterW`；封装统一入口 |
| GPU Engine 实例动态变化 | 占用率跳变/漏计 | 每 tick 重新展开通配符并做实例合并；失败则回退到厂商利用率或 `N/A` |
| 厂商 DLL 缺失或版本不符 | 温度/功耗永远 `N/A` | 动态加载 + 能力探测 + 设置页展示状态 |
| SMART/温度需管理员 | 存储温度不可读 | 默认不提权；显示 `N/A` + tooltip 说明（待用户确认是否提供"以管理员重启"入口） |
| `NtQuerySystemInformation` 结构变化 | 崩溃风险 | 先用 `GetPerformanceInfo` 兜底，未文档化调用加长度校验 |
| 采样线程被慢 API 阻塞 | 曲线卡顿、数据时间戳失真 | 慢速 provider 走独立通道；tick 超预算记录日志 |
| 高 DPI / 多显示器缩放 | 布局错位 | 全部布局用 Layout；图标用 SVG；在 150%/200% 缩放下实测 |

---

## 16. 与其他文档的对应关系

- 规则类约束（禁止项、命名、DoD）→ [AGENTS.md](../AGENTS.md)
- 产品定位与页面信息架构 → [PROJECT.md](PROJECT.md)
- 可验收的需求条目（FR / DA / UI / NF）→ [REQUIREMENTS.md](REQUIREMENTS.md)
- Phase 路线、阶段门禁、工具链与构建命令 → [DEVELOPMENT.md](DEVELOPMENT.md)
---

## 附录 C：Phase 4 数据源实现（Storage & Network）

| 数据 | 实现 |
|---|---|
| 磁盘枚举 / 型号 / 总线 | `\\.\PhysicalDriveN` + `IOCTL_STORAGE_QUERY_PROPERTY`(`StorageDeviceProperty`) |
| 介质类型 | `StorageDeviceSeekPenaltyProperty`（1=HDD，0=SSD） |
| 容量 | `IOCTL_DISK_GET_LENGTH_INFO`，被拒时回退 `IOCTL_DISK_GET_DRIVE_GEOMETRY_EX` |
| 卷 / 归属 | `GetLogicalDrives` + `GetDiskFreeSpaceEx` + `IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS` |
| 温度 / 健康 | NVMe `StorageDeviceProtocolSpecificProperty`（SMART log 0x02）→ 温度 + Critical Warning |
| 读写速度 | PDH `\PhysicalDisk(<index> ...)\Disk Read|Write Bytes/sec` |
| 网络适配器 | `GetAdaptersAddresses`（类型 6/71 且 Up） |
| 网络速率 | PDH `\Network Interface(<desc>)\Bytes Received|Sent/sec` |
| 会话累计 | `速率 × 采样间隔` 积分（`NetworkAccumulator`，纯函数可单测） |

**降级**：SMART 不可读（SATA 未提权 / 设备不支持）→ 温度与健康 `N/A`，`detail` 记录 `AccessDenied`/`Unsupported` 等；网络无计数器 → 该适配器不展示。
---

## 附录 D：Phase 5 电源数据源实现

| 数据 | 实现 |
|---|---|
| 是否有电池 / AC / 电量 / 剩余时间 | `GetSystemPowerStatus`（`BatteryFlag=128` → 无电池；`BatteryLifePercent=255` → 无效；`BatteryLifeTime=-1` → 未知） |
| 电池枚举 | `SetupDiGetClassDevs(GUID_DEVINTERFACE_BATTERY)` + `SetupDiEnumDeviceInterfaces` + `SetupDiGetDeviceInterfaceDetail` |
| 容量 / 健康 / 循环 | `CreateFile` + `IOCTL_BATTERY_QUERY_TAG` + `IOCTL_BATTERY_QUERY_INFORMATION(BatteryInformation)`，30 s 节流 |
| 实时容量 / 电压 / 功率 | `IOCTL_BATTERY_QUERY_STATUS`（每帧） |
| 功率符号 | 采集层归一化：`normalized = -rawRate`（放电为正、充电为负），原始值保留在 `rawRateMW` |
| 健康度 | 多电池加权 `ΣFullCharged / ΣDesigned × 100`；任一电池缺数据 → `N/A`（不静默忽略） |

**降级**：无电池 → `isBatteryPresent=false`，UI 显示 `N/A` + `No battery`；AC 供电 → 剩余时间 `—`（不是 0，也不是错误）；容量不可读 → 健康度 `N/A` 并保留原因。
---

## 附录 E：F1 实时历史曲线数据流

```
SamplerWorker（采样线程，1 Hz）
  └─ MonitorService::snapshotReady
       └─ SnapshotStore::append（UI 线程，环形缓冲 300 点 ≈ 5 分钟）
            └─ MainWindow::setHistory(store->historySnapshot())
                 └─ Page::applyHistory(const core::HistorySnapshot &)
                      └─ 各页面按 RangeSelector 的 1/3/5 分钟窗口切片并绘制
```

- `HistorySeries`：`timestampsMs` + `values`（`nullopt` 表示断线，不插值）。
- 窗口按**真实时间戳**计算（`HistorySeries::window(now, ms)`），不假设固定采样间隔。
- GPU 序列按 `gpuDeviceKey()`（VendorId:DeviceId:名称）过滤，与 GPU 页选择器同键。
- 磁盘序列按 `DiskHistoryEntry::diskIndex`（`PhysicalDriveN` 的 N）逐盘提供，与存储页选择器同键；
  存储页切换磁盘只重取内存中的历史，曲线随选中磁盘变化。
- 页面不访问 `SnapshotStore`，只消费 `HistorySnapshot` 纯数据；切换范围/设备不触发硬件采集。
---

## 附录 F：NVIDIA 显存数据源（F2）

| 指标 | 来源 | 说明 |
|---|---|---|
| 显存总量 | NVML `nvmlDeviceGetMemoryInfo().total` | 厂商权威口径；无 NVML 时回退 DXGI `DedicatedVideoMemory` |
| 显存已用 | NVML `.used` | 设备级；无 NVML 时回退 PDH `GPU Adapter Memory` |
| 显存剩余 | NVML `.free` | 无 NVML 且总量/已用都有时，用 `total - used` 推导并标注 |
| 使用率 | `used / total * 100` | 仅 total > 0 时计算 |

- 设备绑定沿用 `GpuDeviceKey`（P3 的 PCI BDF 匹配），多卡互不串数据。
- NVML 符号 `nvmlDeviceGetMemoryInfo` 为**可选**：缺失时该指标 `Unavailable`，其它指标照常。
- 历史：显存历史序列已移除（GPU 页只保留使用率/温度曲线）。
- **Intel / AMD 显存采集未纳入本阶段**，其显存仍由 DXGI/PDH 通用层提供。
| 显存温度 | NVML `nvmlDeviceGetFieldValues` 字段 82 | 仅 NVIDIA；不支持时 `Unavailable("memory temperature unsupported (code)")`，不得用核心温度替代 |
---

## 附录 G：设置与告警（F3）

- `core::AppSettings` 承载全部用户偏好；`core::AppSettingsStore` 用 `QSettings("Pulse","Pulse")` 持久化，
  读取时做范围校验，非法值回落默认。
- `SettingsPage` 只负责界面与信号（`settingsChanged`）；`main.cpp` 作为装配点负责保存设置、
  应用采样间隔、同步任务栏显示项与告警配置。
- `core::TemperatureAlert` 是纯逻辑：输入快照 + 当前时间，输出「是否提醒」，冷却用时间戳判定，
  因此可离线单测；提醒动作由 `TrayController::showAlert` 执行气泡。
- `core::AlertEngine` 在其之上统一多类提醒：温度（复用 `TemperatureAlert`）、网络不可用（按
  「正常 → 异常」边沿触发）、系统代理已配置但端口不可达、Wi-Fi 频段为 2.4 GHz（进入 2.4 GHz 时
  边沿触发，300 s 冷却；只提醒、不自动切换频段）、磁盘剩余 < 10%、CPU 持续 > 90%。
  全部提醒走同一个气泡出口，同类提醒各自独立冷却，避免刷屏；探测结果超过 60 s 未更新时不下结论。
- 窗口几何用 `AppSettingsStore::saveWindowGeometry/loadWindowGeometry` 存取 `QByteArray`（`QSettings`
  `window/geometry`），`MainWindow` 构造时 `restoreGeometry`、`closeEvent` 保存；UI 不直接读注册表。
- `core::UsageStatistics::percentChangeFromMean` 计算「当前值 vs 窗口均值」的百分比，供 Overview 卡片
  显示参照；样本不足、均值为 0 时返回 `nullopt`，界面不显示该行，而不是显示 0%。
- 开机自启：`core::IAutoStart` 定义契约，`platform::AutoStart` 读写
  `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` 的 `Pulse` 值（命令行带 `--autostart`）。
  `SettingsPage` 只显示状态并发 `autoStartRequested(bool)`，`main.cpp` 装配注册表写入并在失败时回滚勾选；
  启动项指向当前 exe 才算已启用。带 `--autostart` 启动时静默到托盘（托盘不可用则照常显示主窗口），
  重复启动不弹提示框。命令行拼装与匹配逻辑在 `core/startup/StartupCommand`，可离线单测。
---

## 附录 H：网络测速（F4）

用户主动触发的一次性网络吞吐测量，**不进入采样链路**（不是 provider，也不产生 `SystemSnapshot`）。

```
SpeedTestDialog（ui，只依赖 core 接口）
   └─ core::SpeedTestController::start()
        └─ app::SpeedTestService（装配点创建，自己建 QThread）
             └─ app::SpeedTestWorker::run()（工作线程）
                  └─ core::ISpeedTestRunner::run()：实现在 platform
                       └─ platform::SpeedTestRunner（WinHTTP 阻塞调用）
        ← progress / finished 经 QueuedConnection 回 UI
```

| 项 | 约定 |
|---|---|
| 依赖方向 | `ui → core`，`app → platform → core`；UI 不接触 WinHTTP、不建线程 |
| 线程 | 测速期间 1 个临时工作线程，结束即 `quit() + wait()` 回收；不常驻 |
| 取消 | `QAtomicInt` 标志，工作线程在每块读写之间检查；取消后未完成阶段为 `Unavailable("已取消")` |
| 端点 | 延迟/下行：国内 CDN（npmmirror）；上行：Cloudflare `__up`，UI 必须标注「国际线路，仅供参考」 |
| 口径 | 延迟取 5 次最小值；下行限时 8 s、跳过 1.2 s 慢启动后算稳态；上行先发 4 MB 探针（2 s 内完成再用 16 MB 重测）、必须收到 2xx 应答才计时 |
| 单位 | `SpeedTestReport` 只存 B/s；界面固定按 MB/s 显示（换算在 `core::format`），测速中另有实时速率行 |
| 失败 | 指标 `Unavailable` + 原因 → UI 显示 `N/A`；不填 0、不用上次值 |


---

## 附录 I：Wi-Fi 频段诊断与一键切 5GHz

```
NetworkProvider::sample()（采样线程）
   └─ WifiLink::query()（wlanapi；5 秒降频 + 缓存）
        └─ NetworkInfo::{band, channel, radioType, phyRxRateKbps, signalQuality, ...}

NetworkPage「Wi-Fi 频段」面板
   ├─ 只读展示：SSID / 频段 / 信道 / 协议 / 协商速率 / 信号 + 判据提示
   └─ 「切到 5 GHz」按钮（仅 2.4GHz 时出现）
        └─ core::WifiSwitchController::start()
             └─ app::WifiSwitchService（临时工作线程）
                  └─ platform::WifiSwitcher::switchToPreferredBand()（阻塞 2~20 秒）
```

| 项 | 约定 |
|---|---|
| 依赖方向 | `ui → core`，`app → platform → core`；UI 不接触 wlanapi、不建线程 |
| 采样开销 | `WifiLink::query()` 单次 10~30 ms，比 PDH 重一个量级 → provider 内 5 秒缓存，其余帧复用 |
| 切换线程 | 阻塞调用只放临时工作线程，UI 禁用按钮并提示「会短暂断网 2~8 秒」 |
| 权限 | `WlanConnect`/`WlanDisconnect` 不需要管理员权限（操作当前用户自己的配置） |
| 失败行为 | 找不到同 SSID 的 5GHz BSSID 时只返回原因，不改动现有连接 |
| 局限 | 只对「同一 SSID 同时广播 2.4G/5G」有效；路由器把 5G 配成独立 SSID 时应引导用户直接连 |




---

## 附录 J：手动网络诊断（六项检查）

用户点「网络诊断」后跑一次的**只读**体检，同样不进入采样链路、不产生 `SystemSnapshot`。

```
NetworkPage「网络诊断」按钮
   └─ DiagnosisDialog（ui，只依赖 core 接口）
        └─ core::DiagnosisController::start()
             └─ app::DiagnosisService（装配点创建，每次运行新建 QThread）
                  └─ app::DiagnosisWorker::run()（工作线程，阻塞跑完整流程）
                       ├─ platform::DiagnosisProbe::{adapterFacts,ping,tcpConnect,interfaceTraffic,…}
                       ├─ platform::WifiLink::query() / sameChannelApCount()
                       └─ platform::NetworkDiagnostics::probe()（系统代理）
             ← itemStarted / itemReady / progress / finished 经 QueuedConnection 回 UI
```

- 六项严格串行：`DiagnosisWorker` 每开始一项先发 `itemStarted(index)`，UI 把对应行切成「正在检测…」并显示转圈动画（`ui/widgets/Spinner`，QPainter 画的 270° 弧），完成后 `itemReady` 收起动画、填入结论。
- 单项最短展示 320 ms（`kMinStepVisibleMs`）：否则「应用联网」这类毫秒级检查会一闪而过，看不出逐项节奏。
- 取消、异常结束、重跑都用 `setRunning(false)` 统一收掉所有动画，避免残留转圈。

| 检查 | 判据（阈值在 `core/net/NetworkDiagnosis.cpp`） | 用到的系统接口 |
|---|---|---|
| 网络连接 | 网卡 up → 网关 ICMP（4 包 × 700 ms）→ 外网 TCP 443；任一环失败给 Fail | `GetAdaptersAddresses`、`IcmpSendEcho`、`connect()` |
| WLAN 质量 | 非无线 → Skip；信号 < 60%、丢包 > 2%、RTT 抖动 > 50 ms、同频 AP ≥ 5 个 → Warn | `WlanQueryInterface`、`WlanGetNetworkBssList` |
| 网络协议 | 169.254 地址 / 无网关 / 无 DNS / 代理开了但端口不通 → Fail；路径 MTU < 1500 → Warn | `GetIpForwardTable2`、`WinHTTP` 代理探测、DF 位 ICMP |
| DNS | 4 个域名解析成功率与平均时延（> 300 ms Warn）；解析到 0.0.0.0 / 本机/局域网地址判为疑似劫持 | 原始 UDP 查询（不依赖 Dnscache） |
| 后台下载 | 1.5 s 窗口内网卡总吞吐持续 > 1 MB/s → Warn；两次采样失败 → Skip | `GetIfTable2` 计数差分 |
| 应用联网 | Dnscache / WlanSvc / NlaSvc / WinHttpAutoProxySvc 是否运行、hosts 是否屏蔽常见域名、已建立 TCP 连接数 | SCM、hosts 文件、`GetExtendedTcpTable` |

| 项 | 约定 |
|---|---|
| 依赖方向 | `ui → core`，`app → platform → core`；UI 不接触 Win32、不建线程 |
| 线程 | 仅诊断期间 1 个临时线程，结束 `quit() + wait()` 回收；常驻线程数不变（UI + 采样 + 连接探测） |
| 取消 | `std::atomic_bool`，工作线程在每项检查之间检查；已完成的检查结果保留，状态栏显示「已取消」 |
| 进度 | 每完成一项发 `itemReady(index, item)`，界面逐行填结果，不是等全部跑完才刷新 |
| 网卡选择 | 打分挑物理网卡（物理 +5、有网关 +2、默认路由 +1），跳过代理 TUN / 虚拟交换机：TUN 网关不应答 ICMP，拿它测连通性必然误报 |
| 后台流量 | Windows 不提供免提权的按进程吞吐（ESTATS 需逐连接开启收集），因此只判"网卡上有没有持续大流量"，不点名进程 |
| 失败行为 | 单步探测失败不中断整轮，只把该项标为 Fail/Skip 并写原因；N/A 规则同样适用 |