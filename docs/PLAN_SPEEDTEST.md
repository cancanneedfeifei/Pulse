# PLAN_SPEEDTEST.md — 网络测速（F4）

> 状态：**已完成**（2026-11-24）
> 入口：网络详情页右上角「网络测速」按钮 → 独立小窗口

---

## 1. 目标与范围

| 项 | 内容 |
|---|---|
| 目标 | 用户主动点一次，得到 **延迟 / 下行 / 上行** 三个真实测量值 |
| 范围 | `core/speedtest/*`、`platform/win/SpeedTestRunner.*`、`app/SpeedTestService.*`、`ui/speedtest/SpeedTestDialog.*`、网络页入口按钮 |
| 非目标 | 连续后台测速、历史记录、抖动（jitter）、自定义测速节点设置项、多并发连接 |
| 前置 | 仅 Windows（WinHTTP），不引入 Qt Network 模块，不引入第三方库 |

---

## 2. 端点选择（实测依据，2026-11-24 本机）

| 用途 | 端点 | 实测 |
|---|---|---|
| 延迟 / 下行 | `https://cdn.npmmirror.com/binaries/electron/v33.0.0/electron-v33.0.0-win32-x64.zip`（阿里云 npmmirror CDN，115 MB，Content-Length 固定） | 29.6 MB / 2.29 s ≈ 103 Mbps；115 MB 全量 5.19 s ≈ 177 Mbps |
| 上行 | `https://speed.cloudflare.com/__up`（Cloudflare 公共上传端点） | 32 MB 端到端 9.92 s ≈ 27 Mbps |

被排除的候选：

- **中科大 LibreSpeed（test.ustc.edu.cn）**：`garbage.php` / `empty.php` 一律返回 HTTP 500，前端要求 `backend/pow.php` 的工作量证明，不可用。
- **南京大学 / 其它高校测速站**：403 或域名不存在。
- **Ookla 服务器列表 API**：`www.speedtest.net/api/js/servers` 对本机返回 403。
- **测速网 / speedtest.im**：协议私有；speedtest.im 自己的配置里上行同样打 `speed.cloudflare.com/__up`。

**结论**：国内没有免费、合规、可写（能收 POST 任意字节）的公共测速端点。因此：

- 延迟与下行走国内 CDN → 数值真实；
- 上行走 Cloudflare → **受国际出口限制，结果低于真实上行带宽**，UI 必须标注「国际线路，仅供参考」，且小窗口底部写明两个服务器域名。

---

## 3. 分层与线程

```
SpeedTestDialog (pulse_ui, 只依赖 core 接口)
   └─ core::SpeedTestController::start()          ← 抽象 QObject，声明在 core
        └─ app::SpeedTestService                  ← 装配点创建，自己建 QThread
             └─ app::SpeedTestWorker::run()        （工作线程）
                  └─ core::ISpeedTestRunner::run()  ← 实现在 platform
                       └─ platform::SpeedTestRunner（WinHTTP 阻塞调用）
                            └─ progress / finished 经 QueuedConnection 回 UI
```

- 依赖方向不变：`ui → core`、`app → platform → core`；UI 不接触 WinHTTP、不建线程。
- 工作线程只在测速期间存在，结束后 `quit() + wait()`，由 `finished` 信号回收。
- 取消：`QAtomicInt` 标志位，工作线程在每块读写之间检查；取消后各阶段返回 `Unavailable("已取消")`。
- 超时：延迟/下行阶段 8 s，上行 30 s；连接 5 s、收发 8 s（WinHTTP 超时）。

---

## 4. 测量口径

| 指标 | 口径 |
|---|---|
| 延迟 | 小文件连续 5 次 GET（连接复用），取**最小值**，单位 ms |
| 下行 | 限时 8 s 或 240 MB（先到者）读取大文件；`ThroughputMeter` 跳过前 1.2 s 慢启动，用稳态增量算速率 |
| 上行 | POST 16 MB 随机（不可压缩）数据；**必须收到服务端 2xx 才算完成**，用端到端耗时算速率 |

- 速率基础单位是 **B/s**（`SpeedTestReport` 只存 B/s）；界面固定按 **MB/s**（1 MB = 1024 KB）显示，
  换算只发生在 `core::format::splitMegabytesPerSecond()`，与网络页吞吐量的 KB/s、MB/s 口径一致。
- 测速过程中另有一行**实时速率**（`#speedTestLive`，0.1 s 刷新）：下行阶段显示「实时下载 x.xx MB/s」，
  上行阶段显示「实时上传 x.xx MB/s」，结束后清空（结果留在三个指标卡里）。

> 上行最初按「客户端限时写入的字节数」计算，实测 45.2 Mbps，而 curl 同端点 32 MB 只有 27 Mbps——WinHTTP 发送缓冲把速率抬高了。改成端到端应答后回到 28.4 Mbps（≈3.4 MB/s），与 curl 一致。

---

## 5. 数据真实性

- 任何阶段失败 → 该指标 `Unavailable` + 原因，UI 显示 `N/A`，悬停可看原因；不填 0、不用上次值。
- 三项全不可用才算「测速失败」；部分可用 → 「完成（部分指标不可用）」。
- 取消 → 状态显示「已取消」，已完成阶段的结果保留，未完成阶段为 `N/A`。

---

## 6. 验证记录

- `cmake --build --preset mingw-debug` / `mingw-release`：0 warning。
- `ctest --preset mingw-debug`：**24/24 通过**（`tst_speedtest`：吞吐量稳态计算、窗口初态、开始/进度/实时速率/结果/取消、网络页入口；`tst_format`：MB/s 固定口径）。
- 实机（Wi-Fi，Realtek 8821CE，100 Mbps 级线路）实测：
  - 单位改 MB/s、加实时下载速率后：**54 ms / 10.85 MB/s / 3.44 MB/s**（≈86.8 / 27.5 Mbps），
    测速中实时行显示「实时下载 11.24 MB/s」，与网络页吞吐量卡的 11.2 MB/s 一致。

---

## 7. 后续可做

1. 设置页加「自定义测速端点」（下行 URL + 上行 POST URL），企业内网/自建服务器可得到准确上行。
2. 抖动（jitter）：延迟阶段记录 5 次样本的偏差。
3. 测速历史（写入环形缓冲，页面曲线展示）。
