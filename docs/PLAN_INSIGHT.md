# Pulse INSIGHT 第一阶段规划（A1 + 一条规则）

> 状态：**待审核**（2026-11-28）
> 范围：网络链路质量采集（A1）+ 规则引擎的 `wifi.2g4.loss` 一条规则（B 的一部分）
> 明确不做：A2（WLAN 事件）、A3（频段时间线）、A4（历史扩容/落盘）、Python 分析模块

---

## 0. 调研结论（基于当前代码，非设想）

| 事实 | 位置 | 对本阶段的影响 |
|---|---|---|
| 采样 = 单线程 QTimer，默认 1 Hz，可配 | `app/SamplerWorker.{h,cpp}`、`app/MonitorService.cpp` | ICMP 最坏阻塞 1~1.5 s，**绝不能进这个线程** |
| 快照是不可变值类型，跨线程只走信号槽 | `core/model/SystemSnapshot.h`、`app/MonitorService.cpp:30` | 探测结果必须作为值类型投递，不能共享可变状态 |
| 历史 = 内存环形 300 帧（1 Hz≈5 分钟），**无持久化** | `core/store/SnapshotStore.h:20` | 不扩容量、不落盘；分析窗口受此上限约束 |
| `HistorySnapshot` 已有 cpu/memory/netRxTx/diskReadWrite/每 GPU/每盘序列 | `core/model/HistorySnapshot.h` | 新增序列照同一模式加，不改结构 |
| 网络采集只有 PDH 吞吐 + 链路速率 + 会话累计 + Wi-Fi 字段（5 s 缓存） | `platform/win/NetworkProvider.cpp` | 没有任何 RTT/丢包/抖动数据 |
| 延迟数据仅存在于「网络测速」的一次性报告里（对 CDN，不进快照） | `core/speedtest/*`、`ui/speedtest/*` | 不能复用为链路质量数据 |
| 网络页结构：页头 / Hero / 4 指标 / Wi-Fi 频段面板 / 范围选择 / 吞吐曲线 / 网卡表 | `ui/pages/NetworkPage.cpp` | 链路面板插在 Wi-Fi 面板之后、曲线之前 |
| 线程数：UI + 采样 = 2；测速/切频各有临时线程 | `main.cpp` | 新增 1 个常驻探测线程 → 常驻 3 个，未超上限（需在文档说明） |
| 测试用 `pulse_add_test`，在 offscreen 下跑 | `tests/CMakeLists.txt` | 统计逻辑必须做成纯函数以便离线测试 |
| MinGW 自带 `icmpapi.h` 与 `libicmp.a` | `D:/Qt/Tools/mingw1310_64/x86_64-w64-mingw32/{include,lib}` | 链接 `icmp` 即可，无第三方依赖 |
| 默认路由可用 `GetBestRoute2`（iphlpapi 已链接） | `platform/CMakeLists.txt:44` | 网关发现零新增依赖 |

---

## 1. 目标与验收口径（本阶段）

**目标**：让「周期性卡顿」这类问题具备可量化证据 —— 网关/外网的 RTT、丢包、抖动进快照与历史，并在
「2.4 GHz + 网关丢包 > 1% 持续 30 秒」时给出一条可解释的诊断。

**明确的非目标**：
- 不做断连/漫游事件订阅（A2）、不做频段时间线（A3）、不做历史持久化（A4）；
- 不引入 Python/ML/插件；
- 不把 ICMP RTT 当作游戏延迟展示（文案与文档都要说明）。

---

## 2. 数据模型

### 2.1 新增核心结构（`core/model/SystemSnapshot.h`）

```cpp
/// 单个探测目标（网关 / 外网）的滑动窗口统计。
struct ProbeStats {
    QString target;            ///< "192.168.1.1" / "223.5.5.5"，未知为空
    Metric<double> rttLastMs;
    Metric<double> rttAvgMs;
    Metric<double> rttMaxMs;
    Metric<double> lossPercent;
    Metric<double> jitterMs;   ///< 相邻成功样本 RTT 差的绝对均值（公式见 §2.4）
    quint32 sent = 0;          ///< 窗口内已发探测数
    quint32 received = 0;      ///< 窗口内成功回包数
    qint64 windowMs = 0;       ///< 统计窗口长度（网关 30 s / 外网 60 s）
};

struct LinkQualityInfo {
    bool hasGateway = false;
    QString gatewayAddress;
    ProbeStats gateway;
    ProbeStats external;
    qint64 sampledAtMs = 0;    ///< 最近一次探测完成时刻（不等于快照 timestampMs）
    QString detail;            ///< 整体不可用原因（无默认网关 / ICMP 被拦截 / API 错误）
};

struct SystemSnapshot {
    // ... 现有字段不变 ...
    LinkQualityInfo linkQuality;
};
```

**状态语义**（延续 `Metric` 五态）：

| 情况 | 表现 |
|---|---|
| 正常回包 | `Available`，值来自窗口统计 |
| 探测超时 | 计入 `sent`，不计 `received`；`lossPercent` 正常计算 |
| 窗口内样本不足（< 10 个） | RTT/丢包/抖动均为 `Unavailable("样本不足 (n/10)")` |
| 无默认网关（VPN 异常/未联网） | `hasGateway=false` + `detail="无默认网关"`，所有指标 `Unavailable` |
| ICMP API 失败（IcmpCreateFile 等） | `Unavailable("ICMP 不可用：错误码 X")` |
| 窗口内 **收到 0 个回包**（疑似被拦截） | `lossPercent=Unavailable("ICMP 无响应，可能被防火墙拦截")`，**不得报 100% 丢包** |

> 最后一条是防误报的关键：企业网/部分路由器静默丢弃 ICMP，若按 100% 丢包处理，规则会疯狂误报。

### 2.2 历史序列（`core/model/HistorySnapshot.h`）

```cpp
HistorySeries gatewayLoss;      ///< %
HistorySeries gatewayRttAvg;    ///< ms
HistorySeries gatewayJitter;    ///< ms
HistorySeries externalLoss;     ///< %
HistorySeries externalRttAvg;   ///< ms
```

`SnapshotStore::historySnapshot()` 按现有 `buildSeries` 模式从 `m_history` 提取；老代码零改动。

### 2.3 单位与口径

- RTT：ms（`double`），取 **min/avg/max** 三个值；`rttLast` 供 UI 显示瞬时值。
- 丢包：`(sent - received) / sent × 100`，仅当 `sent ≥ 10` 时给出。
- 抖动：见 §2.4，只统计**连续两次都成功**的样本对。
- 时间：全部用毫秒 epoch；探测结果自带 `sampledAtMs`，**不与快照时间戳混用**（快照可能比探测晚 0~1 s）。

### 2.4 抖动定义（写死在 core，可单测）

```
对窗口内按时间排序的成功样本 RTT r[0..n-1]：
jitter = mean( |r[i] - r[i-1]| ), i = 1..n-1
n < 3 → Unavailable("样本不足")
```

不使用 RFC3550 的平滑抖动（需要固定包间隔与序号），上式对"周期性卡顿"更直观。

---

## 3. 采集实现

### 3.1 进程/线程结构

```
UI 线程
 ├── SnapshotStore（历史，300 帧）
 └── MonitorService（PulseSampler 线程）
      └── SamplerWorker（QTimer 1 Hz）
           ← 队列信号（值类型 ProbeResult）
           └── 写入下一份 SystemSnapshot.linkQuality

ProbeService（新增，独立 QThread "PulseProbe"）
 └── ProbeWorker（两个 QTimer：网关 1 Hz、外网 5 s）
      └── platform::NetworkProbe（Win32 IcmpSendEcho，阻塞但只在探测线程）
```

- **为什么单独线程**：`IcmpSendEcho` 在目标不可达时最坏阻塞到超时（1 s / 1.5 s），远超 AGENTS §5 的
  50 ms 阈值，必须走独立通道；采样线程只做"接收最新结果"。
- 常驻线程从 2 增到 3（UI + 采样 + 探测），未超过 §5.6 的上限；`docs/ARCHITECTURE.md` 需登记。
- 探测线程与采样线程之间只传 `ProbeResult` 值类型（`Qt::QueuedConnection`），无锁、无共享可变状态。

### 3.2 网关发现（`platform/win/NetworkProbe.cpp`）

```cpp
GetBestRoute2(nullptr, 0, nullptr, &dest(0.0.0.0/0), 0, &bestRoute, &addr);
gateway = addr.NextHop;      // 无默认路由 → ERROR_NOT_FOUND → hasGateway=false
```

- 每 30 s 或探测连续失败 3 次时重新发现网关（VPN 拨号、Wi-Fi 漫游会改默认路由）。
- VPN 场景：默认路由指向 VPN 虚拟网关时，"网关 RTT"测的是 VPN，不是 LAN —— **UI 显示目标 IP**，文档写明局限。

### 3.3 ICMP 探测

| 参数 | 网关 | 外网 |
|---|---|---|
| 频率 | 1 Hz | 5 s |
| 超时 | 1000 ms | 1500 ms |
| 负载 | 32 B 随机/固定填充 | 同左 |
| 统计窗口 | 30 s | 60 s |
| 目标 | 默认网关（自动） | `223.5.5.5`（常量，可后续改设置） |

- `IcmpCreateFile` 句柄随线程创建/销毁（RAII）；`IcmpSendEcho` 返回 0 时按 `GetLastError()` 分类：
  `ERROR_IP_REQ_TIMED_OUT` → 超时；其它 → API 错误。
- 睡眠/唤醒：检测两次探测间隔 > 5 s 时清空窗口，避免睡眠期间被算成丢包。
- 普通用户权限：`IcmpSendEcho`（ICMP.DLL）在 Vista+ 不需要管理员，**但必须真机验证**（见 §7）。

### 3.4 统计（`core/quality/LinkQualityStats.{h,cpp}`，纯逻辑）

```cpp
class LinkQualityStats {
public:
    explicit LinkQualityStats(qint64 windowMs, qint64 minSamples = 10);
    void record(qint64 sentAtMs, std::optional<double> rttMs);   // nullopt = 超时
    ProbeStats snapshot(qint64 nowMs) const;                     // 顺便淘汰过期样本
    void reset();
};
```

- 内部用 `std::deque<Sample>`，过期样本在 `snapshot()` 时淘汰（无需定时器）。
- 不依赖 Qt 时间（时间由调用方传入），可离线单测。

---

## 4. 规则引擎（本阶段仅一条规则）

### 4.1 结构（`core/diagnosis/DiagnosisEngine.{h,cpp}`）

```cpp
enum class FindingSeverity { Info, Warn, Critical };

struct FindingEvidence { QString label; QString value; };   // "网关丢包" / "3.8%（30 秒，120 包）"

struct DiagnosisFinding {
    QString id;                 // "wifi.2g4.loss"
    FindingSeverity severity = FindingSeverity::Warn;
    QString title;              // "Wi-Fi 处于 2.4 GHz 且存在丢包"
    QString detail;             // 现象 + 时间窗
    std::vector<FindingEvidence> evidence;
    QString suggestion;         // "建议切到 5 GHz"
};

class DiagnosisEngine {
public:
    std::vector<DiagnosisFinding> evaluate(const SystemSnapshot &snapshot,
                                           const HistorySnapshot &history,
                                           qint64 nowMs);
    void reset();
private:
    qint64 m_sinceMs = -1;      // 条件首次成立时刻（跨帧状态）
};
```

- 引擎是**有状态**的（用于"持续 30 秒"），状态只有 `m_sinceMs` 一个整数，线程安全由调用方保证
  （只在 UI 线程的 `snapshotAppended` 回调里调用，开销 < 0.1 ms）。
- 不读 `SnapshotStore`，只吃 `HistorySnapshot` + 当前快照，便于离线测试。

### 4.2 `wifi.2g4.loss` 判定链

| 步骤 | 条件 | 不满足时 |
|---|---|---|
| 1 | 存在无线网卡且 `band == 2.4GHz` | 清空计时，返回空 |
| 2 | `gateway.lossPercent` 为 `Available` 且 `sent ≥ 10` | 清空计时，返回空（证据不足） |
| 3 | `lossPercent > 1.0` | 清空计时，返回空 |
| 4 | 条件连续成立 `now - since ≥ 30000 ms` | 记录 `since`，暂不产出 |
| 5 | 产出 finding，`m_sinceMs` 保持（不重复弹） | — |

**证据字段**（全部来自快照，不估算）：
`频段/信道/协议/协商速率`、`网关丢包（窗口内 n/m 包）`、`RTT 平均/最大`、`抖动`、`持续时长`。

**防误报**：
- 窗口内 `received == 0` → 判定为「ICMP 被拦截」，不产出 finding（§2.1 最后一行）。
- 5 GHz 下丢包不触发（即使丢包很高，也归因不明，留给后续规则）。
- 证据不足（`Unavailable`）时只允许产出 `Info` 级「无法判断：缺少网关探测数据」，不产出确定性结论。

### 4.3 结果如何到达 UI

`main.cpp` 在 `snapshotAppended` 回调里调用 `engine.evaluate(...)` → `window.setDiagnosis(findings)`
→ `MainWindow` 转发给 `NetworkPage`（与现有 `setSpeedTestController` 一样的注入方式，不新增全局状态）。

---

## 5. UI 改动（`ui/pages/NetworkPage.{h,cpp}`）

在「Wi-Fi 频段」面板之后、范围选择器之前插入：

**A. 链路质量面板**（`SectionPanel("链路质量")` + `KeyValueTable`）

```
网关  192.168.1.1    丢包 3.8%   RTT 平均 10.3 ms   最大 330 ms   抖动 12.4 ms   样本 120/120
外网  223.5.5.5      丢包 0.0%   RTT 平均 24.1 ms   最大 41 ms    抖动 3.2 ms    样本 11/12
```

- 不可用显示 `N/A`，悬停给原因（沿用现有 `metricText` 风格，`Metric.detail` 作 tooltip）。
- 面板整体在没有网关时隐藏，与 Wi-Fi 面板一致。

**B. 丢包曲线**（复用 `LineChart`，Axis 模式）

- 两条序列：网关丢包、外网丢包；Y 轴 0~100%；单位 `%`；时间窗口跟现有 `RangeSelector`。
- 与吞吐曲线并列，不新建图表控件。

**C. 诊断卡**（`SectionPanel("诊断")`）

- 有 finding 时：标题（warning/success 色）+ 现象 + 证据键值 + 建议；
- 无 finding 时隐藏（不占位）；
- 文案固定标注「ICMP RTT 不等于游戏内延迟」。

---

## 6. 涉及文件清单

### 新增

| 文件 | 内容 |
|---|---|
| `src/core/quality/LinkQualityStats.h/.cpp` | 滑动窗口统计（纯逻辑，可单测） |
| `src/core/diagnosis/DiagnosisEngine.h/.cpp` | 规则引擎 + `wifi.2g4.loss` |
| `src/platform/win/NetworkProbe.h/.cpp` | 网关发现 + `IcmpSendEcho` 封装 |
| `src/app/ProbeService.h/.cpp` | 探测线程与定时器，产出 `ProbeResult` |
| `tests/tst_linkquality.cpp` | 统计窗口/样本不足/抖动/超时 |
| `tests/tst_diagnosis.cpp` | 规则触发、持续时长、防误报 |
| `tests/tst_probe_helpers.cpp` | 网关地址格式化、ICMP 状态映射（不触网） |

### 修改

| 文件 | 改动 |
|---|---|
| `src/core/model/SystemSnapshot.h` | `ProbeStats` / `LinkQualityInfo` / 快照字段 |
| `src/core/model/HistorySnapshot.h` | 5 条新序列 |
| `src/core/store/SnapshotStore.{h,cpp}` | 提取新序列 |
| `src/app/SamplerWorker.{h,cpp}` | 新增槽接收 `ProbeResult`，写入下一帧 |
| `src/app/MonitorService.{h,cpp}` | 转发探测结果到 worker（队列信号） |
| `src/ui/pages/NetworkPage.{h,cpp}` | 链路面板 + 丢包曲线 + 诊断卡 |
| `src/ui/mainwindow/MainWindow.{h,cpp}` | `setDiagnosis(findings)` 转发 |
| `src/main.cpp` | 创建 `ProbeService`、连接、`DiagnosisEngine` 装配 |
| `src/platform/CMakeLists.txt` | 新文件 + `icmp` 库 |
| `src/core/CMakeLists.txt`、`src/CMakeLists.txt` | 新文件 |
| `tests/CMakeLists.txt` | 3 个新测试（`tst_probe_helpers` 需链 `pulse_platform`） |
| `docs/ARCHITECTURE.md` | 线程数 2→3、链路质量数据流、ICMP 口径 |
| `docs/PLAN_INSIGHT.md` | 本文件（实施后补“结果”章节） |

---

## 7. 风险与对策

| 风险 | 影响 | 对策 |
|---|---|---|
| **ICMP 被静默拦截**（企业网/路由器） | 误报"100% 丢包" | 窗口内 `received == 0` 时判 `Unavailable`，规则不触发；UI 明示"可能被拦截" |
| 探测线程被超时拖慢 | 外网探测堆积 | 外网 5 s 一次、超时 1.5 s，串行执行；若上一轮未完成则跳过本轮 |
| VPN 改默认路由 | "网关"实为 VPN 网关 | 每 30 s 重新发现；UI 显示目标 IP；文档写明 |
| 睡眠/唤醒 | 把休眠算成丢包 | 探测间隔 > 5 s 时清空窗口 |
| 采样间隔可配（0.5~5 s） | 快照与探测时间不对齐 | 所有统计按毫秒时间戳，不按帧序号；规则用 `now - since` 而非帧数 |
| 2.4 GHz 但丢包 < 1% | 规则不触发（符合设计） | UI 仍显示频段告警（已有），诊断卡不出现 |
| 普通用户权限 | ICMP 不可用 | 已确认 `IcmpSendEcho` 不需要管理员，**仍需真机非管理员验证** |
| ICMP RTT ≠ 游戏延迟 | 用户误读 | UI 面板标题写「ICMP RTT」；诊断文案注明；文档登记 |

---

## 8. 验收标准（可逐条勾选）

**功能**
1. 网络页出现「链路质量」面板，网关与外网各显示 RTT 当前/平均/最大、丢包、抖动、样本数。
2. 无默认网关时面板隐藏；ICMP 失败时显示 `N/A` + 原因（tooltip 可读）。
3. 丢包曲线随 `RangeSelector`（1/3/5 分钟）联动，`nullopt` 处断线。
4. 2.4 GHz + 网关丢包 > 1% 持续 ≥ 30 s 时出现诊断卡，证据字段完整（频段/信道/丢包/样本/时长）。
5. 5 GHz 或丢包 ≤ 1% 或样本不足时**不出现**诊断卡。
6. 窗口内 `received == 0` 时不出现"丢包 100%"结论。

**工程**
7. `cmake --build --preset mingw-debug` / `mingw-release`：0 warning。
8. `ctest --preset mingw-debug`：全部通过（含新增 3 个测试）。
9. 新增统计逻辑有单测覆盖：窗口过期、样本不足、超时计入丢包、抖动公式、规则持续时间。
10. 普通用户（非管理员）下探测正常；ICMP 被拦截时降级为 `N/A` 而非 0。
11. 静置时 CPU 无明显变化（1 Hz 采样进程 CPU < 1%）；常驻线程 = 3。
12. 探测线程阻塞不影响采样：人为制造 1.5 s 超时（探测不可达地址），采样间隔抖动 < 50 ms。
13. `docs/ARCHITECTURE.md` 更新线程数与数据流；本文件补「实施结果」。

**真实网络验证（必须实测）**
14. 当前网络：网关 RTT/丢包有值，与 `ping` 结果同量级。
15. 切到 2.4 GHz：若丢包 > 1%，30 秒后出现诊断；若丢包 ≤ 1%，不出现（记录实际值）。
16. 断网：`hasGateway=false` 或 `N/A` + 原因，不崩溃、不误报。

---

## 9. 排期（人天，含测试与文档）

| 天 | 内容 | 产出 |
|---|---|---|
| D1 | 模型 + `NetworkProbe`（网关发现 + ICMP）+ 手工验证 | 能打印网关/外网 RTT |
| D2 | `LinkQualityStats` + 单元测试 + `SnapshotStore`/`HistorySnapshot` 序列 | 统计正确、可单测 |
| D3 | `ProbeService` 线程 + `SamplerWorker` 接入 + 网络页面板与曲线 | UI 可见实时数据 |
| D4 | `DiagnosisEngine` + 规则 + 诊断卡 + 3 个测试 + 文档 + 真机验收 | 全量 DoD 通过 |

合计 **4 人天**（乐观 3、保守 5.5）。不含 A2/A3/A4/Python。

---

## 10. 待确认

1. **外网目标**：默认 `223.5.5.5`（阿里 DNS）是否可接受？是否需要做成设置项（本阶段建议写死常量，减少 UI 改动）。
2. **诊断卡位置**：放在「链路质量」面板内部，还是单独一个「诊断」面板（本方案选后者）。
3. **规则阈值**：丢包 > 1%、持续 30 s、最少 10 个样本 —— 是否按此执行。
4. **是否需要在第一阶段就暴露「样本不足」的 Loading 文案**（当前方案用 `N/A` + 原因，不新增状态）。
