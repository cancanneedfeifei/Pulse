# Phase 1B — UI Development 实施计划

> **For agentic workers:** REQUIRED SUB-SKILL: 用 `subagent-driven-development`（推荐）或 `executing-plans` 逐任务实现。步骤用 `- [ ]` 勾选跟踪。

**Goal:** 在 Phase 1A 的骨架上做出 Pulse 的完整界面（8 个页面 + 组件库），全部使用设计占位数据，不接任何真实采集。

**Architecture:** 界面分为 `ui/theme`（token 与 QSS）、`ui/widgets`（8 个可复用组件）、`ui/pages`（8 个页面）、`ui/mainwindow`（壳）。数据侧只引入 `core/model` 的值类型（`DataStatus` / `SystemSnapshot`），页面通过 `setSnapshot()` 接收一份 DEMO 快照；UI 不知道数据来自哪里。

**Tech Stack:** C++20 · Qt 6.12.0 Widgets · CMake 3.30.5 · Ninja · MinGW-w64 GCC 13.1.0 · Qt Test

**Spec:** [docs/UI_DESIGN.md](../UI_DESIGN.md)（v1.0 已冻结）

---

## Global Constraints

- 构建：`cmake --preset mingw-debug` / `--build --preset mingw-debug`；Release 同理；产物固定在 `D:/PulseBuild/<preset>`（ASCII 路径，**不得**改回仓库内）。
- 测试：`ctest --preset mingw-debug --output-on-failure`。
- 每个任务结束必须：Debug + Release 均构建通过、**零新增警告**、`ctest` 全绿、然后提交。
- 颜色只能取自 `theme::colors()` 的 7 个 token；禁止出现十六进制字面量（QSS 里用 `@token` 占位符）。
- 禁止 `setStyleSheet()` 内联；样式只来自 `resources/qss/pulse.qss`。
- 禁止动画、阴影、渐变；禁止引入任何第三方库。
- 本阶段禁止：采集、线程、Win32 API、厂商 SDK、数据库、网络。
- 每个组件必须把 `N/A` 当作默认分支处理，调用方不得写 `hide()`。
- 主要不变量：**任何页面在"全部指标不可用"时也必须正常显示，且卡片高度不跳动**。

---

## Review Focus

实现完成后重点回归这五类输入/条件（每个都在对应任务的测试里钉住）：

1. **窗口缩到 1024×640**：卡片文字不截断、不出现横向滚动、Overview 不溢出。
2. **全 `N/A` 场景**：八个页面都能正常渲染，数值区显示 `N/A`，布局高度与有值时不跳变。
3. **曲线中段出现空值**：必须断线，不能把两侧的点用直线连起来（伪造数据）。
4. **快速切页 / 连点卡片**：导航选中态与 `QStackedWidget` 当前页始终一致，不出现"高亮 A 页、显示 B 页"。
5. **高 DPI（125% / 150%）**：1px 边框不被抹掉，图表线不糊成一团。

---

## Task 1: 主题、数据模型与测试骨架

**Files:**
- Create: `src/core/model/DataStatus.h`、`src/core/model/SystemSnapshot.h`
- Create: `src/core/CMakeLists.txt`
- Create: `src/ui/theme/Theme.h`、`src/ui/theme/Theme.cpp`
- Create: `resources/pulse.qrc`、`resources/qss/pulse.qss`
- Create: `tests/CMakeLists.txt`、`tests/tst_theme.cpp`
- Modify: `CMakeLists.txt`（加 `resources`、`tests` 子目录）、`src/CMakeLists.txt`（加 `core`）、`src/ui/CMakeLists.txt`（加 theme 源文件）

**Interfaces:**
- Produces: `pulse::core::DataStatus`（`Loading/Available/Unavailable/Error/Stale`）、`pulse::core::Metric<T>{std::optional<T> value; DataStatus status; QString detail;}`、`pulse::core::SystemSnapshot{ qint64 timestampMs; CpuInfo cpu; std::vector<GpuInfo> gpus; MemoryInfo memory; std::vector<StorageInfo> drives; std::vector<NetworkInfo> network; PowerInfo power; }`
- Produces: `pulse::ui::theme::colors()` 返回 `const Colors&`（字段 `background/surface/secondarySurface/primary/text/secondaryText/border`）；`pulse::ui::theme::metrics()` 返回 `const Metrics&`（`gap/pagePadding/cardPadding/radiusCard/radiusChip/radiusBar`）
- Produces: `pulse::ui::theme::loadStyleSheet()` → `QString`（读取 `:/qss/pulse.qss` 并把 `@background` 等替换成实际色值）

- [ ] **Step 1: 写失败测试 `tests/tst_theme.cpp`**
  断言：7 个颜色 token 的 `name()` 分别等于 `#0b0f14 #151c25 #1c2632 #a3ff5f #e8edf2 #8b98a8 #28323e`；`metrics().cardPadding == 16`；`loadStyleSheet()` 不含 `@background` 字样且包含实际色值。
- [ ] **Step 2: 跑测试确认失败** — `ctest --preset mingw-debug -R tst_theme --output-on-failure`，期望编译失败（target 不存在）。
- [ ] **Step 3: 实现模型与 Theme** — `pulse_core` 建成 **INTERFACE** 库（只含头文件，避免空 `.cpp`）；`pulse_ui` PUBLIC 链接 `pulse_core`；QSS 只放一条 `QWidget { background: @background; color: @text; }` 起步。
- [ ] **Step 4: 跑测试确认通过** — `ctest ... -R tst_theme`，PASS。
- [ ] **Step 5: 提交** — `feat(ui): add theme tokens, data model headers and test harness`

---

## Task 2: 主窗口壳（TopBar + SideNav + 页面栈）

**Files:**
- Create: `src/ui/NavId.h`、`src/ui/mainwindow/TopBar.{h,cpp}`、`src/ui/mainwindow/SideNav.{h,cpp}`
- Modify: `src/ui/mainwindow/MainWindow.{h,cpp}`、`src/ui/CMakeLists.txt`
- Create: `tests/tst_shell.cpp`

**Interfaces:**
- Produces: `enum class pulse::ui::NavId { Overview, Cpu, Gpu, Memory, Storage, Network, Power, Settings, Count }`
- Produces: `SideNav::navRequested(NavId)`、`SideNav::setCurrent(NavId)`、`SideNav::count()` → `int`（=8）
- Produces: `MainWindow::showPage(NavId)`；`MainWindow::currentPage()` → `NavId`
- Consumes: `theme::colors()`

- [ ] **Step 1: 写失败测试 `tests/tst_shell.cpp`**
  断言：`SideNav().count() == 8`；第 2 项文字为 `CPU`、最后一项为 `SETTINGS`；`MainWindow` 构造后 `currentPage() == NavId::Overview`；调用 `showPage(NavId::Storage)` 后 `currentPage() == NavId::Storage`；用 `QSignalSpy` 确认点击第 3 个按钮发出 `navRequested(NavId::Gpu)`。
- [ ] **Step 2: 跑测试确认失败**。
- [ ] **Step 3: 实现壳** — TopBar 56px（品牌/主机名/`DEMO` chip/时钟）；SideNav 220px（`QButtonGroup` + 8 个 checkable `QPushButton`，图标 16px 用 `QIcon` 占位）；内容区 `QStackedWidget`，先放 8 个空 `QWidget` 占位；`Ctrl+1..8` 快捷键。
- [ ] **Step 4: 跑测试确认通过**；再 `Start-Process` 启动一次，确认窗口出现且标题为 `Pulse`。
- [ ] **Step 5: 提交** — `feat(ui): add application shell with top bar and side navigation`

---

## Task 3: 基础组件（6 个）

**Files:**
- Create: `src/ui/widgets/BarMeter.{h,cpp}`、`MetricTile.{h,cpp}`、`StatusPill.{h,cpp}`、`PageHeader.{h,cpp}`、`SectionPanel.{h,cpp}`、`KeyValueTable.{h,cpp}`
- Modify: `src/ui/CMakeLists.txt`
- Create: `tests/tst_widgets.cpp`

**Interfaces:**
- `BarMeter::setValue(const core::Metric<double>&)`、`BarMeter::setMax(double)`
- `MetricTile(QString label, QWidget* parent)`、`MetricTile::setValue(const core::Metric<double>&, QString unit, int decimals)`
- `StatusPill::setState(StatusPill::State, QString text)`，`enum class State { Neutral, Active }`
- `PageHeader(QString title, QWidget* parent)`、`setSubtitle(QString)`、`setTrailing(QWidget*)`
- `SectionPanel(QString title, QWidget* parent)`、`setContent(QWidget*)`
- `KeyValueTable::addRow(QString key, QString value)`、`clear()`

- [ ] **Step 1: 写失败测试** — 断言：`BarMeter` 在 `value=150` 时内部比例为 1.0、`value=-1` 时为 0、`Unavailable` 时 `isNa()` 为真；`MetricTile` 在 `Unavailable` 时显示的文本为 `N/A`；`KeyValueTable` 加两行后 `rowCount() == 2`，`clear()` 后为 0；`PageHeader` 的 `title()` 与传入一致。
- [ ] **Step 2: 跑测试确认失败**。
- [ ] **Step 3: 实现六个组件** — 全部用 `objectName` 供 QSS 选择；`BarMeter` 用 `paintEvent` 画轨道+填充（高 4、圆角 2）；`N/A` 一律 `secondaryText`。
- [ ] **Step 4: 跑测试确认通过**。
- [ ] **Step 5: 提交** — `feat(ui): add base widgets (meter, tile, pill, header, panel, table)`

---

## Task 4: `LineChart`（Spark / Axis 双模式）

**Files:**
- Create: `src/ui/widgets/LineChart.{h,cpp}`
- Create: `tests/tst_linechart.cpp`

**Interfaces:**
- `enum class ChartMode { Spark, Axis }`
- `struct Series { QColor color; std::vector<std::optional<double>> points; }`
- `LineChart::setMode(ChartMode)`、`setSeries(std::vector<Series>)`、`setRange(double min, double max)`
- **纯函数（供测试）**：`static std::vector<std::pair<int,int>> LineChart::segments(const std::vector<std::optional<double>>&)` —— 返回连续有效点的 `[起, 止]` 下标区间。

- [ ] **Step 1: 写失败测试** — `segments({1,2,nullopt,4,5,6})` 返回 `{{0,1},{3,5}}`；全空返回空表；全有效返回 `{{0,n-1}}`；`Axis` 模式下 60 点、range `[0,100]` 时 Y 轴刻度数为 4。
- [ ] **Step 2: 跑测试确认失败**。
- [ ] **Step 3: 实现** — 抗锯齿、线宽 1.5、仅横向 3 条网格（`border` 35%）、最新点 3px、空值断线、无动画；`Axis` 画 4 个 Y 标签（11px `secondaryText`），`Spark` 不画轴。
- [ ] **Step 4: 跑测试确认通过**。
- [ ] **Step 5: 提交** — `feat(ui): add LineChart with axis and spark modes`

---

## Task 5: `MetricCard` 与 Overview 页

**Files:**
- Create: `src/ui/widgets/MetricCard.{h,cpp}`、`src/ui/pages/OverviewPage.{h,cpp}`
- Create: `src/app/DemoSnapshot.{h,cpp}`（集中放 DEMO 值，便于 Phase 2 一次性删除）
- Create: `tests/tst_overview.cpp`
- Modify: `src/ui/mainwindow/MainWindow.cpp`（把占位页换成真页面）

**Interfaces:**
- `MetricCard(QString title, NavId target, QWidget* parent)`、`setPrimary(const core::Metric<double>&, QString unit, int decimals)`、`setSecondaryText(QString)`、`setSecondaryMeter(const core::Metric<double>&)`、`setFooter(QString)`、`setSpark(std::vector<Series>)`、信号 `navigateRequested(NavId)`
- `OverviewPage::setSnapshot(const core::SystemSnapshot&)`
- `pulse::app::demoSnapshot()` → `core::SystemSnapshot`

- [ ] **Step 1: 写失败测试** — 点 `MetricCard(NavId::Cpu)` 发出 `navigateRequested(NavId::Cpu)`；全 `Unavailable` 快照下 `OverviewPage` 的六张卡仍存在且高度不为 0；`setPrimary` 传 `Unavailable` 时卡片文字含 `N/A`。
- [ ] **Step 2: 跑测试确认失败**。
- [ ] **Step 3: 实现** — 按 UI_DESIGN §3 的 3/1/2 网格（`QGridLayout`，列宽 1:1:1，行高 168/196/112）；卡片 hover 提亮 + 右下角 `→`；点击发信号，`MainWindow` 统一跳转。
- [ ] **Step 4: 跑测试确认通过**；启动程序目视 Overview。
- [ ] **Step 5: 提交** — `feat(ui): add metric cards and overview dashboard`

---

## Task 6: 六个详情页

**Files:**
- Create: `src/ui/pages/{CpuPage,GpuPage,MemoryPage,StoragePage,NetworkPage,PowerPage}.{h,cpp}`
- Create: `tests/tst_pages.cpp`

**Interfaces:**
- 每页统一：`Page::setSnapshot(const core::SystemSnapshot&)`；构造函数 `explicit Page(QWidget* parent = nullptr)`
- 每页顶层 `objectName` 分别为 `cpuPage/gpuPage/memoryPage/storagePage/networkPage/powerPage`

- [ ] **Step 1: 写失败测试** — 对六个页面分别：构造不崩溃；`setSnapshot(全 Unavailable)` 后 `findChild<QLabel*>("heroValue")` 文本为 `N/A`；`objectName` 正确。
- [ ] **Step 2: 跑测试确认失败**。
- [ ] **Step 3: 实现六页** — 按 UI_DESIGN §4 的骨架（PageHeader → HeroRow → Chart → Detail）与各页专属明细（每核网格 / 盘列表 / 网卡列表 / 键值表）。
- [ ] **Step 4: 跑测试确认通过**；逐页目视检查。
- [ ] **Step 5: 提交** — `feat(ui): add six hardware detail pages`

---

## Task 7: Settings 页

**Files:**
- Create: `src/ui/pages/SettingsPage.{h,cpp}`
- Create: `tests/tst_settings.cpp`

**Interfaces:**
- `SettingsPage::samplingIntervalMs()` → `int`（默认 1000）、`setSamplingIntervalMs(int)`
- 下拉可选值：`500 / 1000 / 2000 / 5000`

- [ ] **Step 1: 写失败测试** — 默认值 1000；`setSamplingIntervalMs(2000)` 后读回 2000；传入非法值 999 时保持原值不变。
- [ ] **Step 2: 跑测试确认失败**。
- [ ] **Step 3: 实现** — 三个 `SectionPanel`：外观（显示"深色主题（唯一）"并禁用切换）、采样间隔下拉、关于（版本 `0.1.0`）。
- [ ] **Step 4: 跑测试确认通过**。
- [ ] **Step 5: 提交** — `feat(ui): add settings page shell`

---

## Task 8: 视觉验收与收尾

**Files:**
- Modify: `src/ui/mainwindow/MainWindow.cpp`（尺寸/间距微调）、`resources/qss/pulse.qss`（补齐类选择器）
- Modify: `docs/DEVELOPMENT.md`（1B 状态）、`README.md`（状态与已实现功能）

- [ ] **Step 1: 逐条走 UI_DESIGN §8 视觉验收清单**（10 条），记录结果。
- [ ] **Step 2: 两档尺寸截图**（1024×640 / 1280×720），确认无溢出、无截断。
- [ ] **Step 3: 全 `N/A` 回归** — 用全 Unavailable 快照启动一次，确认八页均正常。
- [ ] **Step 4: `grep` 检查无硬编码色值、无内联 `setStyleSheet`** — `rg -n "#[0-9a-fA-F]{6}|setStyleSheet" src/`，期望只命中 `Theme.cpp` 的 token 定义。
- [ ] **Step 5: 双 preset 全量重建 + ctest 全绿 + 提交** — `feat(ui): complete phase 1B interface`

---

## 完成定义（1B DoD）

- [ ] 8 页可达，导航顺序与 UI_DESIGN §2 一致
- [ ] Overview 六卡 + 点击跳转可用
- [ ] 六个详情页各有专属明细形态
- [ ] 1024×640 / 1280×720 无溢出
- [ ] 颜色全部来自 token；无内联样式
- [ ] 全 `N/A` 场景不崩、不塌陷
- [ ] 曲线空值断线
- [ ] Debug/Release 零警告，`ctest` 全绿
- [ ] `DEMO` 徽标常驻，Phase 2 删除点已集中在 `src/app/DemoSnapshot.*`
