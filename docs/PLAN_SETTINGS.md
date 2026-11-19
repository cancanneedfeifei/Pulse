# PLAN_SETTINGS：设置页与高温告警

> 状态：已实现（本地提交，未推送）。

## 目标

把设置页从「3 张卡片」升级为「左侧分区导航 + 右侧卡片」，改动立即生效并持久化；
同时实现完整的高温告警链路（阈值 → 采样侧判定 → 托盘气泡提醒）。

## 页面结构

| 分区 | 内容 | 生效方式 |
|---|---|---|
| 主界面 | 关闭窗口时最小化到托盘 | 立即（`MainWindow::closeEvent`） |
| 任务栏 | 监控条显隐；CPU/GPU/内存/VRAM 显示项 | 立即（`TaskbarMonitor::setDisplayOptions`） |
| 监控项 | 采样间隔（500/1000/2000/5000 ms）；图表默认范围（1/3/5 分钟） | 立即（`MonitorService::setIntervalMs`、页面 `setChartRangeSeconds`） |
| 告警阈值 | 启用开关、温度阈值（40–110 °C）、提醒间隔（10–600 s） | 立即（`TemperatureAlert::configure`） |
| 关于 | 版本、设置存储位置 | 只读 |

底部「重置默认」：恢复 `core::AppSettings` 默认值并写回。

## 数据与持久化

- `core::AppSettings`：纯数据结构，默认值即产品默认。
- `core::AppSettingsStore`：`QSettings("Pulse","Pulse")`，读写带范围校验（非法值回落默认）。
  Windows 落在 `HKCU\Software\Pulse\Pulse`。
- 托盘菜单「任务栏监控」与设置页双向同步：托盘切换会写回设置。

## 告警链路

```
SamplerWorker（1 Hz / 可配）
  └─ SnapshotStore::append
       └─ MainWindow 更新
            └─ TemperatureAlert::check(snapshot, now)
                 ├─ 取 CPU 与所有 GPU 温度的最大值
                 ├─ 未启用 / 未超阈值 / 冷却期内 → 不弹
                 └─ 否则 → TrayController::showMessage（8 秒气泡）
```

- 纯逻辑 `TemperatureAlert` 可在无硬件环境下单测；
- 冷却时间默认 60 s，避免高温时刷屏；
- 只报一个最热的传感器，标题里带设备名。

## 测试

| 套件 | 覆盖 |
|---|---|
| `tst_settings` | 默认值、applySettings、变更信号、重置、分区切换、QSettings 往返 |
| `tst_alerts` | 禁用、未超阈值、超阈值、冷却、最热设备、重置冷却、无数据 |

手动验证：向注册表预置 `taskbar/showGpu=0` 等，启动后任务栏只显示 CPU，证明「加载 → 应用」链路。

## 未包含

- 负载 / 磁盘 / 网络速率阈值告警（当前只做温度）
- 开机自启、主题切换（深色为唯一主题）
- 「硬件与系统」只读汇总（详情页已覆盖）