# PLAN_WIFI.md — Wi-Fi 频段诊断 + 一键切 5GHz

> 状态：**已完成**（2026-11-27）
> 入口：网络详情页「Wi-Fi 频段」面板 + 「切到 5 GHz」按钮

---

## 1. 为什么做

来自一次真实故障（复盘见模块包 `docs/诊断结论.md`）：网卡粘在 2.4GHz，链路速率恒定 72.2 Mbps
但到网关丢包 3.75%，下行只有 26.8 Mbps；切到 5GHz 后丢包 0%、下行 145~206 Mbps。

**只看链路速率看不出问题**（72 Mbps 在 2.4GHz 是正常值），必须把 `频段 / 信道 / 协议` 摆出来，
并让「切到 5GHz」成为可执行动作，而不是一句提示。

---

## 2. 分层与职责

```
platform::WifiLink        wlanapi 只读查询（频段/信道/协议/协商速率/信号）
platform::WifiSwitcher    wlanapi 动作：定向到同 SSID 的 5GHz BSSID 重连
core::WifiBand/NetworkInfo 字段（数据模型，唯一的频段枚举）
core::WifiSwitchController UI 看到的抽象接口（QObject + finished 信号）
app::WifiSwitchService    临时工作线程里跑阻塞切换，结果转回 UI
ui::NetworkPage           面板展示 + 按钮 + 判定文案
```

> 模块包原本建议在 `NetworkPage` 里直接 `QtConcurrent::run(platform::WifiSwitcher::...)`。
> 那样会让 `pulse_ui` 依赖 `pulse_platform`，违反依赖铁律，因此改为 core 接口 + app 实现的
> 注入方式（与网络测速同一套模式）。

---

## 3. 采样与开销

- `WifiLink::query()` 单次 10~30 ms（`WlanOpenHandle` + `WlanEnumInterfaces` + `WlanGetNetworkBssList`），
  比 PDH 采样重一个量级。
- `NetworkProvider` 内**降频到 5 秒一次**并缓存，其余采样帧复用缓存值；采样仍是 1 Hz。
- 有线网卡不查询、字段保持默认值，面板整块隐藏。

---

## 4. 判定与文案

| 观察 | 面板提示 | 按钮 |
|---|---|---|
| 2.4 GHz | `2.4 GHz · 信道 N · 802.11n — 2.4 GHz 易受干扰（丢包/掉速），建议切到 5 GHz`（warning 色） | 显示、可用 |
| 5 / 6 GHz | `5 GHz · 信道 N · 802.11ac — 频段正常`（success 色） | 隐藏 |
| 频段未知 | `… — 频段未知（拿不到中心频率）` | 隐藏 |
| 无无线网卡 | 面板隐藏 | — |
| Wi-Fi 未连接 | `Wi-Fi 未连接` | 隐藏 |

切换中：按钮文案变「正在切换…」并禁用；完成后提示结果（成功 success / 失败 danger），
结果文案保留到频段真正变化为止。

---

## 5. 切换行为与风险

- 做法：找同 SSID 且中心频率 ≥ 3000 MHz 里信号最好的 BSSID → `WlanDisconnect` → 带
  `pDesiredBssidList` 的 `WlanConnect` → 轮询回读校验；默认最多 2 次尝试、每次 8 秒。
- 阻塞 2~20 秒，**只在工作线程执行**；期间 Wi-Fi 会短暂断开 2~8 秒。
- 不需要管理员权限。
- 路由器没开 5GHz 时返回「周围没有该 SSID 的 5GHz/6GHz 信号」，**不会破坏现有连接**。
- 只适用于「同一 SSID 同时广播双频」；5G 是独立 SSID 时要用户自己换网络。

---

## 6. 两个 MinGW 头文件坑（已绕开，勿"顺手修正"）

1. `windot11.h` 只枚举到 `dot11_phy_type_ht`；vht/he/eht 用数值兜底（8/9/10）。
2. `windot11.h` 把 `DOT11_BSSID_LIST.BSSIDs` 错定义为裸 MAC 数组，而 `WlanConnect` 运行时期望
   `DOT11_BSSID_ENTRY` 数组。`WifiSwitcher.cpp` 按真实布局自定义了 `DesiredBssidEntry/List`
   再 `reinterpret_cast` 传入——改成头文件里的类型能编译，但**运行时会连不上**。

---

## 7. 验证记录

- 构建：`mingw-debug` / `mingw-release` 0 warning。
- 测试：`ctest --preset mingw-debug` **24/24 通过**；新增 3 条页面级用例
  （无无线网卡时隐藏、5GHz 判为正常且不显示按钮、2.4GHz 告警 + 点击切换 + 结果回显）。
- 实机（Realtek 8821CE，当前 5 GHz）：面板显示
  `SSID HUAWEI-004R7F / 5 GHz / 信道 149 / 802.11ac / 390 Mbps / 100%`，
  提示「5 GHz · 信道 149 · 802.11ac — 频段正常」，切换按钮不出现；与 `tools/check-band.ps1` 输出一致。
- **未验证**：2.4GHz → 5GHz 的真实切换路径。本机当前就在 5GHz，无法在不改路由器设置的前提下
  构造 2.4GHz 关联；该路径由 `WifiSwitcher`（模块包作者已在真实故障中验证）+ 页面级用例的
  状态机测试覆盖。需要真机验收时请在 2.4GHz 下点一次按钮。

---

## 8. 后续可做

1. 到网关的丢包/延迟采样（模块包 `tools/monitor.ps1` 逻辑），比吞吐更能说明 2.4GHz 干扰。
2. 5G 为独立 SSID 时，列出周围可用 5G SSID 并引导切换。
3. 频段变化历史（曲线标注切换时刻）。
