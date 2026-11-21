# PLAN_TASKBAR：任务栏监控条

> 状态：已实现（本地提交，未推送）。

## 目标

在任务栏中显示一行硬件实时数据（CPU/GPU 使用率与温度、内存、网络、独显显存），
视觉上像"长在任务栏里"的一串文字：无背景、无边框。

## 平台限制

Windows 11 已移除 DeskBand，**第三方无法真正把控件嵌入任务栏**。
因此实现为：无边框、透明、置顶、**鼠标穿透**的窄窗口，精确覆盖任务栏空白区（托盘左侧）。
视觉与"嵌入"一致，但它是覆盖层。

## 设计

| 项 | 方案 |
|---|---|
| 控件 | `src/ui/widgets/TaskbarMonitor.{h,cpp}` |
| 窗口 | `Tool | FramelessWindowHint | WindowStaysOnTopHint | WindowTransparentForInput | WindowDoesNotAcceptFocus` |
| 背景 | `WA_TranslucentBackground`，绘制前用 `CompositionMode_Source` 清空 |
| 定位 | `QScreen::availableGeometry()` 与 `geometry()` 之差推导任务栏矩形；支持底部/顶部任务栏；垂直任务栏隐藏 |
| 位置 | 贴在任务栏**上沿**（窗口底边 = 任务栏顶边），**最右侧顶格** |
| 刷新 | 跟随 `snapshotAppended`（1 Hz）；定位每 1.5 s 复查一次（任务栏尺寸/自动隐藏） |
| 内容 | 两行：`CPU x% x°C  GPU x% x°C` / `内存 x/xG  VRAM x/xG`（不显示网络） |
| 颜色 | 标签 `text`（提亮），CPU/显存 `primary`，GPU `cyan`；文字带 1 px 深色投影，浅色壁纸下可读 |
| 显隐 | 托盘右键「任务栏监控」勾选，默认显示；不持久化 |
| 数据缺失 | 显示 `N/A`，不显示 0 |

## 已知取舍

1. 悬浮在任务栏上沿，会覆盖最大化窗口的右下角一小块（鼠标穿透，不影响点击）。
2. 任务栏自动隐藏时，取不到任务栏矩形 → 自动隐藏，恢复后 1.5 s 内重新出现。
3. 垂直任务栏（左右侧）本版本不支持。
4. 不写注册表，重启后恢复默认显示。

## 测试

- `tst_widgets`：`buildLines()` 两行内容、格式化、缺失数据为 `N/A`
- 手动：任务栏截图验证位置与观感
## 全屏应用（游戏）下的行为

- 全屏（无边框）后 Windows 隐藏任务栏，`availableGeometry == geometry`。
  旧实现此时直接隐藏悬浮条；现改为**退化到屏幕底部 40 px 条带**，因此在无边框全屏游戏里仍可见。
- **独占全屏（exclusive fullscreen）**：游戏绕过 DWM 合成，任何普通置顶窗口都无法覆盖，
  包括本悬浮条。这类游戏需切换到「无边框窗口 / 窗口化全屏」才能看到。
- 自动隐藏任务栏时同样走底部条带回退（任务栏滑出时会盖住悬浮条，属预期）。