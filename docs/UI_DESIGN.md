# Pulse UI 设计规范（Phase 1B）

> 状态：**v1.0 已冻结**（2026-11-06）。Phase 1B 的界面实现以此为准。
> 约束来源：[PROJECT.md §3](PROJECT.md)（信息架构）、[AGENTS.md §8](../AGENTS.md)（视觉与配色）、[ARCHITECTURE.md](ARCHITECTURE.md)（分层）。
> 本文只描述**界面与组件**，不涉及数据采集。任何与本文冲突的实现都应先改本文。

---

## 0. 范围与前提

| 项 | 内容 |
|---|---|
| 适用阶段 | Phase 1B（UI Development） |
| 数据 | **无真实数据**；全部指标走 `Metric<T>`，绝大多数显示 `N/A`，曲线用固定示例点并标注 `DEMO` |
| 技术 | Qt Widgets + 单一 QSS + QPainter 自绘；无动画、无阴影、无渐变 |
| 不做 | 采集、线程、Windows API、厂商 SDK、数据库、网络 |

---

## 1. 主窗口整体布局

```text
┌──────────────────────────────────────────────────────────────────────────┐
│ TopBar  h=56                                                              │
│  PULSE ──────────────  hostname · Windows 11 · ● DEMO · 21:34:56          │
├──────────┬───────────────────────────────────────────────────────────────┤
│ SideNav  │  PageHeader  h=64      title 20px / subtitle 12px              │
│ 220px    ├───────────────────────────────────────────────────────────────┤
│          │  Content（QStackedWidget）                                      │
│ 8 items  │  padding 24px · 卡片间距 16px · 可垂直滚动                       │
└──────────┴───────────────────────────────────────────────────────────────┘
```

**尺寸**

| 项 | 值 |
|---|---|
| 默认窗口 | 1280 × 720 |
| 最小窗口 | 1024 × 640 |
| TopBar | 高 56 |
| SideNav | 宽 220 |
| 内容区内边距 | 24（四边） |
| 卡片间距 | 16 |
| 窗口边框 | 保留系统标题栏，不做 frameless |

**TopBar 三段布局**

| 区域 | 内容 | 规格 |
|---|---|---|
| 左 | `PULSE` 品牌字 | 20px、weight 600、letter-spacing 2px、`primary` |
| 中 | `hostname · Windows 11 (build)` | 12px、`secondaryText`、超出省略 |
| 右 | 状态点 + `DEMO` 徽标 + 时钟 | 状态点 8px 圆；徽标 4px 圆角 chip；时钟等宽 `HH:mm:ss` |

> 状态点颜色：1B 一律 `secondaryText`（无真实采样）。`DEMO` 徽标为 `primary` 文字 + `primary` 20% 透明底。

---

## 2. 左侧导航与页面切换

```text
┌──────────────────┐
│ ▎OVERVIEW        │  选中：左 2px primary 竖条 + secondarySurface 底
│  CPU             │       文字 text（600），图标 primary
│  GPU             │  hover：secondarySurface 底
│  MEMORY          │  常态：文字 secondaryText，图标 secondaryText
│  STORAGE         │
│  NETWORK         │  行高 40，左右内边距 16，圆角 6，外边距 2/8
│  POWER           │
│  ──────────────  │  1px border 分隔线，上下间距 8
│  SETTINGS        │
└──────────────────┘
```

**结构**

- `SideNav`（QWidget）+ `QVBoxLayout`：7 个硬件项 + 分隔线 + `SETTINGS`。
- 控件：`QButtonGroup(exclusive)` + 8 个 `QPushButton`（checkable、flat、图标 16px 在左）。
- 顺序**固定**：OVERVIEW → CPU → GPU → MEMORY → STORAGE → NETWORK → POWER → SETTINGS。

**交互**

| 行为 | 结果 |
|---|---|
| 点击导航项 | `MainWindow::showPage(NavId)` → `QStackedWidget::setCurrentIndex` |
| 点击 Overview 卡片 | 卡片发 `navigateRequested(NavId)`，走同一个 `showPage` |
| `Ctrl+1..8` | 快捷切页（可选，默认启用） |
| 切页动画 | **无** |

8 个页面在构造时全部创建（轻量 QWidget），不做懒加载。

---

## 3. Overview 信息架构

```text
┌───────────────┬───────────────┬───────────────┐
│ CPU           │ GPU           │ MEMORY        │
│ 62°           │ 71°           │ 12.4 / 32.0GB │
│ ▓▓▓▓▓░░░  38% │ ▓▓▓▓░░░░  54% │ ▓▓▓░░░░░  39% │
│ i7-12700H     │ RTX 3060      │ —             │
├───────────────┼───────────────┼───────────────┤
│ NETWORK       │ STORAGE       │ POWER         │
│ ↓ 128.4 MB/s  │ 412 / 931 GB  │ 86%           │
│ ↑ 12.6 MB/s   │ ▓▓▓░  44%     │ On AC         │
│ 60s 双线趋势   │ —             │ —             │
└───────────────┴───────────────┴───────────────┘
```

**布局规则**：3 列 × 2 行，六张卡片**等宽等高**（三列等拉伸、两行等拉伸，`minHeight 200`）。
上排 CPU / GPU / MEMORY，下排 NETWORK / STORAGE / POWER；整页高度均分，不再保留"Network 大型卡"。

**卡片规格**

| 卡片 | 主数值 | 次行 | 底部 |
|---|---|---|---|
| CPU | 使用率 30px 等宽 + `%` | 有数据时 `ACPI zone NN °C` | 型号 11px 省略 |
| GPU | 温度 30px 等宽 + `°C` | 使用率 + `BarMeter` | 型号 11px 省略 |
| MEMORY | `已用 / 总量` 30px 等宽 | 使用率 + `BarMeter` | — |
| NETWORK | `↓` + 速率 30px | `↑` + 速率 | 60s 双线趋势（无坐标轴）+ 网卡名 |
| STORAGE | `已用 / 总量` 30px | `BarMeter` + 百分比 | — |
| POWER | 电量 30px | 充电状态 | — |

**规则**

- 六张卡**全部可点击**：hover 时边框提亮（`primary` 25%）、右下角出现 `→`。
- 数值缺失 → 主数值位置显示 `N/A`（`secondaryText`，与数值同字号，不改变卡片高度）。
- Network 趋势图：`LineChart` 的 Spark 模式，两条线（下行 `primary`、上行 `secondaryText`），60 点示例数据。
- 首页**只此一处**曲线，不放其它历史图。

---

## 4. 详情页布局

**统一骨架**（六页同族、结构不同）

```text
PageHeader     CPU                                    [i7-12700H · 12C/24T]
HeroRow        38%              62°C        3.8GHz      45W          h=120
               ↑48px 主值       ↑24px 副值 ×3（含单位）
Chart          使用率（0–100，60s，带 Y 轴）                            h=180
Detail         每核占用 / 盘列表 / 网卡列表 / 键值表                    自适应
```

| 页面 | Hero 主指标 | 副指标（3 个） | 图表 | 明细区 |
|---|---|---|---|---|
| CPU | 使用率 | ACPI 热区温度（须标注来源）/ 当前频率 / 功耗 | 使用率曲线 0–100 | 每核占用：网格小号 `BarMeter`（12–24 个） |
| GPU | 使用率 | 温度 / 显存已用 / 功耗（+风扇） | 使用率曲线 | 显存占用条 + 核心/显存频率 `KeyValueTable` |
| MEMORY | 使用率 | 已用 / 可用 / 总量 | 使用率曲线 | 提交量、缓存 `KeyValueTable` |
| STORAGE | 系统盘使用率 | 读速率 / 写速率 / 盘数量 | 读写双线 | 盘列表：型号 · 类型 · 容量条 · 温度 · SMART |
| NETWORK | 下行速率 | 上行 / 累计↓ / 累计↑ | 上下行双线 | 网卡列表：名称 · 类型 · 状态 · 速率 |
| POWER | 电量 | 充电状态 / 剩余时间 / 功率 | 电量曲线（无数据则整块 N/A） | 电池信息 `KeyValueTable`（健康度、设计容量…） |
| SETTINGS | — | — | — | 三个 `SectionPanel`：外观（深色，禁用态）/ 采样间隔（下拉 500–5000ms）/ 关于（v0.1.0） |

**详情页规则**

- Hero 主值 48px 等宽，单位 13px `secondaryText`，紧贴数值右侧。
- 副指标用 `MetricTile`：标签 11px `secondaryText` 在上，数值 24px 等宽在下。
- 详情页的"明细区"必须是该域**专属**的形态（每核网格 / 盘列表 / 网卡列表），不得放同一个通用表格了事。
- 页面内容超过可视高度时，内容区滚动，PageHeader 不动。

---

## 5. 设计规范

### 5.1 颜色（只用 7 个 token）

| 用途 | token | 值 |
|---|---|---|
| 页面背景 | `background` | `#0B0F14` |
| 卡片 / 面板 | `surface` | `#151C25` |
| 次级面板、hover 底、进度轨道 | `secondarySurface` | `#1C2632` |
| 强调、选中、主数值、进度填充 | `primary` | `#A3FF5F` |
| 主文字、数值 | `text` | `#E8EDF2` |
| 标签、单位、坐标轴、`N/A`、图标 | `secondaryText` | `#8B98A8` |
| 边框、分隔线 | `border` | `#28323E` |

派生色**只允许**通过透明度产生：hover 边框 `primary` 25%、图表网格 `border` 35%、面积填充 `primary` 8%。

托盘任务栏监控条按本次功能需求增加模块识别色，不改变上述 7 个基础 token：CPU 使用 `blue`（`#78A5FF`），GPU 使用 `purple`（`#B08CFF`）；实时/过期状态分别复用现有 `success` / `warning` token。

> 不新增状态色 token。常规页面的异常状态仍用 `N/A` + 文字说明表达；托盘卡片仅复用现有 `warning` token 标识过期状态。

### 5.2 字体

| 用途 | 字体栈 | 字号 | 字重 |
|---|---|---|---|
| 品牌 | Segoe UI Variable → Segoe UI | 20 | 600，letter-spacing 2 |
| 页标题 | 同上 | 20 | 600 |
| 区块标题 | 同上 | 16 | 600 |
| 正文 / 标签 | 同上 | 13 / 11 | 400 |
| 详情 Hero 数值 | Cascadia Mono → Consolas | 48 | 600 |
| 卡片主数值 | 同上 | 32 | 600 |
| 次级数值 | 同上 | 24 / 20 | 500 |
| 单位 | UI 字体 | 11 / 13 | 400 |

行高统一 1.4；导航标签 12px、大写、letter-spacing 0.08em。

### 5.3 间距与形状

| 项 | 值 |
|---|---|
| 间距刻度 | 4 / 8 / 12 / 16 / 24 / 32 |
| 卡片内边距 | 16 |
| 卡片间距 | 16 |
| 页面内边距 | 24 |
| 圆角 | 卡片 6 · chip 4 · 进度条 2 |
| 边框 | 1px，`border` |
| 阴影 / 渐变 | **无** |

### 5.4 卡片

- `surface` 底 + 1px `border` + 圆角 6 + 内边距 16。
- hover：底 `secondarySurface`，边框 `primary` 25%。
- 标题 11px `secondaryText`，大写，letter-spacing 0.08em（如 `CPU`、`MEMORY`）。

### 5.5 图表（`LineChart`，QPainter）

| 项 | 规格 |
|---|---|
| 线宽 | 1.5px，抗锯齿 |
| 面积填充 | `primary` 8%（仅 Axis 模式可选） |
| 网格 | **仅横向** 3 条，`border` 35% |
| 坐标轴 | Axis 模式：Y 轴 4 个刻度 + 11px 标签；Spark 模式：无轴 |
| 窗口 | 60 秒（60 点 @1s） |
| 最新点 | 3px 实心圆 |
| 空值 | **断线**，不插值、不连直线 |
| 动画 / 交互 | 无（1B 不做 tooltip 与缩放） |

### 5.6 进度条 `BarMeter`

轨道 `secondarySurface`、填充 `primary`、高 4、圆角 2；数值 ≤ 0 时不绘制填充；`N/A` 时整条绘制为 `border` 色 15% 并显示 `N/A`。

---

## 6. UI 组件复用规范

### 6.1 组件清单

| 组件 | 文件 | 职责 | 使用位置 |
|---|---|---|---|
| `MetricCard` | `ui/widgets/MetricCard.*` | Overview 卡片：标题 + 主值 + 次值 + 可选趋势 + 可点击 | Overview ×6 |
| `MetricTile` | `ui/widgets/MetricTile.*` | 标签 + 数值 + 单位（详情页副指标） | 全部详情页 |
| `BarMeter` | `ui/widgets/BarMeter.*` | 0–100 / 0–max 进度条 | 卡片、详情、每核 |
| `LineChart` | `ui/widgets/LineChart.*` | 历史曲线，两种模式：`Axis` / `Spark` | Overview 与详情 |
| `StatusPill` | `ui/widgets/StatusPill.*` | 圆点 + 文字的状态标记 | TopBar、Network、Settings |
| `PageHeader` | `ui/widgets/PageHeader.*` | 页标题 + 副标题 + 右侧插槽 | 全部页面 |
| `SectionPanel` | `ui/widgets/SectionPanel.*` | 带标题的内容容器（surface + 边框） | 详情区块、Settings |
| `KeyValueTable` | `ui/widgets/KeyValueTable.*` | 两列键值表 | 详情页明细 |

### 6.2 硬规则

1. **组件只接收值或 `Metric<T>`**，不持有数据源、不查询、不缓存。
2. **`N/A` 是组件的默认分支**：调用方不写 `if (无值) hide()`，组件自己处理布局占位。
3. 尺寸由布局决定；组件只提供 `sizeHint()`；除条形高度外不写死像素尺寸。
4. 样式**只**通过 `objectName` / 动态属性 + 单一 QSS；**禁止** `setStyleSheet()` 内联。
5. 页面只做"组合 + 绑定"；绘制逻辑只存在于 `LineChart` 与 `BarMeter`。
6. 不建立组件基类继承树，不做泛型模板组件——八个组件各自独立。
7. 组件不得 include `core/` 以外的业务层；1B 阶段不依赖 `platform` / `hardware`。

### 6.3 页面与组件关系

- 每个页面一个文件（`ui/pages/XxxPage.*`），构造函数接收 `QWidget* parent`。
- 页面通过 `setSnapshot(const SystemSnapshot&)` 接收数据（1B 用 DEMO 快照）。
- 页面之间不互相引用；跳转只通过 `navigateRequested(NavId)` 信号。

---

## 7. DEMO 占位策略（1B 专用）

| 项 | 做法 |
|---|---|
| 指标值 | 多数为 `Unavailable`（显示 `N/A`），少数给固定示例值（如 CPU 38%、内存 12.4/32.0 GB）用于验证布局 |
| 曲线 | 固定数组（非随机），并标注 DEMO |
| 标注 | TopBar 常驻 `DEMO` 徽标；README/DEVELOPMENT 说明"1B 展示的是设计占位" |
| 退出条件 | Phase 2 接入真实数据时，必须删除徽标与全部示例值（AGENTS §6.5） |

---

## 8. 视觉验收清单（1B 完成时逐条过）

- [ ] 8 个页面均可到达，导航顺序与本文一致
- [ ] Overview 六卡布局符合 §3，卡片可点击跳转
- [ ] 详情页各自使用专属明细形态，不是首页卡片放大
- [ ] 1024×640 与 1280×720 两档下无溢出、无文字截断、无横向滚动
- [ ] 所有颜色来自 token，无硬编码色值（grep 检查）
- [ ] 所有 `N/A` 显示一致，tooltip/说明存在
- [ ] 图表空值断线正确，无数值伪造
- [ ] 键盘可达：Tab 可遍历导航与卡片，焦点可见
- [ ] 无 `setStyleSheet` 内联、无渐变、无阴影、无动画
- [ ] Debug/Release 均构建通过、零警告

---

## 9. 明确不做（1B 边界）

Sidebar 之外的多级导航、页面切换动画、深色/浅色主题切换、图表缩放与 tooltip、导出、通知、托盘、开机自启、任何采集与线程。

---

## 10. 待确认（不阻塞 1B）

1. `danger` / `warning` 状态色（AGENTS 附录 B 第 10 项）。
2. 网格线是否单独 token（当前用 `border` 35%）。
3. Overview 的 Storage 容量口径与 Network 口径（附录 B 第 8、9 项）。
---

## 附录：实时曲线规范（F1）

| 元素 | 规范 |
|---|---|
| 时间范围 | 1 / 3 / 5 分钟，`RangeSelector`（`#rangeButton`），默认 1 分钟 |
| X 轴 | 显示 `-{span}s` / `-{span/2}s` / `现在` 三个真实时间标签 |
| Y 轴 | 4 个刻度，最高刻度附带单位后缀（`%` / `°C` / `MB/s` / `KB/s`） |
| 空态 | 无任何有效点时居中显示“暂无历史数据” |
| 断线 | 缺失点必须断开，不得插值或补 0 |
| 配色 | CPU/内存/使用率 `primary`；磁盘读/网络收 `cyan`；磁盘写/网络发/GPU 温度 `purple` |
### GPU 显存区块（F2）

| 元素 | 规范 |
|---|---|
| 数值 | `{已用} / {总量}`，GB 保留 1 位小数（如 `0.1 GB / 4.0 GB`） |
| 百分比 | 右上角 `{x.x}% 已用`，`primary` 色 |
| 进度条 | `BarMeter`，取值 `memoryUsagePercent`，N/A 时显示空轨 |
| 剩余 | 底部 `剩余 {x.x} GB`，`secondaryText` |
| 历史曲线 | 无（GPU 页仅保留「使用率历史」曲线） |
| 缺失 | 一律 `N/A`，不得显示 0 |
### 应用图标（F2 后）

| 用途 | 资源 |
|---|---|
| 可执行文件图标（资源管理器/任务栏固定） | `resources/icons/pulse.ico`（16–256 px 多尺寸） |
| 窗口图标 | `app.setWindowIcon(":/icons/pulse-256.png")` |
| 托盘图标 | 按 16/20/24/32/40/48/64 逐尺寸加载 `:/icons/pulse-<size>.png` |
| 设计稿 | 深色圆角方块 + 蓝白渐变脉搏「P」 |

图标由 `resources/icons/*.png` 与 `pulse.rc` 打进可执行文件，不依赖外部文件。
### 设置页（F3）

- 左侧 `QListWidget#settingsNav`（150 px）：主界面 / 任务栏 / 监控项 / 告警阈值 / 关于；
  选中项 `secondarySurface` 背景 + 左侧 2 px `primary` 竖条。
- 右侧 `QStackedWidget#settingsContent`，每个分区若干 `SectionPanel` 卡片。
- 控件：自绘 `QCheckBox` 指示器（选中为 `primary` 底 + 深色对勾 `:/icons/check.svg`）；
  `QSpinBox`/`QDoubleSpinBox`/`QComboBox` 统一 `secondarySurface` 底 + `border` 边。
- 底部右对齐「重置默认」按钮（`#resetSettingsButton`）。
- 所有改动立即生效，无「确定/取消」。