#include "platform/win/SpeedTestRunner.h"

#include <algorithm>
#include <atomic>
#include <thread>
#include <vector>

#include <windows.h>
#include <winhttp.h>

#include <QByteArray>
#include <QElapsedTimer>
#include <QRandomGenerator>
#include <QString>
#include <QThread>
#include <QUrl>

#include "core/speedtest/ThroughputMeter.h"

namespace pulse::platform {
namespace {

constexpr const wchar_t *kUserAgent = L"Pulse/0.1 (Windows; speed test)";

// 延迟与下行：国内 CDN（阿里云 npmmirror）。同一域名保证口径一致。
constexpr const char *kLatencyUrl =
    "https://cdn.npmmirror.com/binaries/node/v20.18.1/SHASUMS256.txt";
constexpr const char *kDownloadUrl =
    "https://cdn.npmmirror.com/binaries/electron/v33.0.0/electron-v33.0.0-win32-x64.zip";
// 上行：Cloudflare 公共上传端点。国内没有免费可写的公共测速端点，
// 因此上行结果受国际出口限制，UI 必须标注“仅供参考”。
constexpr const char *kUploadUrl = "https://speed.cloudflare.com/__up";

constexpr int kLatencySamples = 5;
constexpr qint64 kPhaseBudgetMs = 8000;
constexpr qint64 kProgressIntervalMs = 100;
constexpr qint64 kChunkBytes = 64 * 1024;
constexpr qint64 kDownloadCapBytes = 240LL * 1024 * 1024;
// 上行用自适应载荷：固定 16 MB 在国内国际出口（实测 1~4 Mbps）下必然撞 30 s 超时，
// 所以先发 4 MB 探针；探针在 2 s 内完成说明链路够快，再用 16 MB 重测取更稳的平均值。
constexpr qint64 kUploadProbeBytes = 4LL * 1024 * 1024;
constexpr qint64 kUploadMaxBytes = 16LL * 1024 * 1024;
constexpr qint64 kUploadFastMs = 2000;
constexpr qint64 kUploadDeadlineMs = 30000;
// 多线程下载：4 条独立连接并行拉同一个文件，聚合吞吐更接近浏览器/下载器体验。
// 这 4 条连接只在本阶段存在，结束即 join（线程数理由见 docs/PLAN_SPEEDTEST.md）。
constexpr int kParallelConnections = 4;
constexpr int kParallelPollMs = 50;

using ProgressFn = std::function<void(const core::SpeedTestProgress &)>;
using CancelFn = std::function<bool()>;

struct Target {
    std::wstring host;
    std::wstring path;
    INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
    bool secure = true;
    QString display;
};

bool parseTarget(const char *url, Target *target)
{
    const QUrl parsed = QUrl::fromEncoded(QByteArray(url));
    if (!parsed.isValid() || parsed.host().isEmpty()) {
        return false;
    }

    target->host = parsed.host().toStdWString();
    QString path = parsed.path();
    if (path.isEmpty()) {
        path = QStringLiteral("/");
    }
    if (parsed.hasQuery()) {
        path += QLatin1Char('?') + parsed.query();
    }
    target->path = path.toStdWString();
    target->secure = parsed.scheme().compare(QLatin1String("https"), Qt::CaseInsensitive) == 0;
    target->port = static_cast<INTERNET_PORT>(parsed.port(target->secure ? 443 : 80));
    target->display = parsed.host();
    return true;
}

QString errorText(const char *stage, DWORD code)
{
    // 常见 WinHTTP 错误给出可执行的解释，避免只有数字。
    switch (code) {
    case ERROR_WINHTTP_CANNOT_CONNECT:
        return QStringLiteral("%1：无法连接服务器（系统代理是否指向未运行的代理软件？）")
            .arg(QLatin1String(stage));
    case ERROR_WINHTTP_NAME_NOT_RESOLVED:
        return QStringLiteral("%1：域名解析失败（检查 DNS）").arg(QLatin1String(stage));
    case ERROR_WINHTTP_TIMEOUT:
        return QStringLiteral("%1：请求超时").arg(QLatin1String(stage));
    case ERROR_WINHTTP_CONNECTION_ERROR:
        return QStringLiteral("%1：连接被中断（TLS 或网络不稳定）").arg(QLatin1String(stage));
    default:
        break;
    }
    return QStringLiteral("%1（WinHTTP %2）").arg(QLatin1String(stage)).arg(code);
}

/// WinHTTP 会话：一次测速内复用连接，TLS 走系统 Schannel。
class Session
{
public:
    Session()
    {
        // 直连：测速要测真实链路，不能被系统代理的带宽/可用性污染。
        // （代理失效时 AUTOMATIC_PROXY 会直接 12029，见 NetworkDiagnostics 的说明。）
        m_handle = WinHttpOpen(kUserAgent, WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME,
                               WINHTTP_NO_PROXY_BYPASS, 0);
        if (m_handle != nullptr) {
            WinHttpSetTimeouts(m_handle, 5000, 5000, 8000, 8000);
        }
    }

    ~Session()
    {
        if (m_handle != nullptr) {
            WinHttpCloseHandle(m_handle);
        }
    }

    Session(const Session &) = delete;
    Session &operator=(const Session &) = delete;

    HINTERNET handle() const { return m_handle; }

private:
    HINTERNET m_handle = nullptr;
};

/// 单个请求：连接 + 请求句柄的 RAII 包装。
class HttpRequest
{
public:
    HttpRequest(HINTERNET session, const Target &target, const wchar_t *method)
        : m_connect(WinHttpConnect(session, target.host.c_str(), target.port, 0))
    {
        if (m_connect == nullptr) {
            return;
        }
        m_request = WinHttpOpenRequest(m_connect, method, target.path.c_str(), nullptr, WINHTTP_NO_REFERER,
                                       WINHTTP_DEFAULT_ACCEPT_TYPES,
                                       target.secure ? WINHTTP_FLAG_SECURE : 0);
        if (m_request == nullptr) {
            return;
        }

        DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
        WinHttpSetOption(m_request, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy));
    }

    ~HttpRequest()
    {
        if (m_request != nullptr) {
            WinHttpCloseHandle(m_request);
        }
        if (m_connect != nullptr) {
            WinHttpCloseHandle(m_connect);
        }
    }

    HttpRequest(const HttpRequest &) = delete;
    HttpRequest &operator=(const HttpRequest &) = delete;

    bool isValid() const { return m_request != nullptr; }

    /// totalLength >= 0 时按该长度发 body（随后用 write() 逐块写入）。
    bool send(qint64 totalLength = 0, const wchar_t *headers = nullptr)
    {
        const DWORD headerLength = headers == nullptr ? 0 : static_cast<DWORD>(-1);
        const DWORD total = totalLength <= 0 ? 0 : static_cast<DWORD>(totalLength);
        return WinHttpSendRequest(m_request, headers == nullptr ? WINHTTP_NO_ADDITIONAL_HEADERS : headers,
                                  headerLength, WINHTTP_NO_REQUEST_DATA, 0, total, 0)
               != FALSE;
    }

    bool receiveResponse() { return WinHttpReceiveResponse(m_request, nullptr) != FALSE; }

    DWORD statusCode() const
    {
        DWORD code = 0;
        DWORD size = sizeof(code);
        WinHttpQueryHeaders(m_request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &code, &size, WINHTTP_NO_HEADER_INDEX);
        return code;
    }

    HINTERNET handle() const { return m_request; }

private:
    HINTERNET m_connect = nullptr;
    HINTERNET m_request = nullptr;
};

/// 读一块响应体；返回 false 表示数据流结束或读取失败。
bool readChunk(HINTERNET request, std::vector<char> *buffer, DWORD *read)
{
    DWORD available = 0;
    if (WinHttpQueryDataAvailable(request, &available) == FALSE || available == 0) {
        return false;
    }

    const DWORD todo = std::min<DWORD>(available, static_cast<DWORD>(kChunkBytes));
    buffer->resize(static_cast<std::size_t>(todo));
    if (WinHttpReadData(request, buffer->data(), todo, read) == FALSE) {
        return false;
    }
    return *read > 0;
}

bool isCancelRequested(const CancelFn &isCancelled)
{
    return isCancelled != nullptr && isCancelled();
}

void publish(const ProgressFn &onProgress, core::SpeedTestPhase phase, double bytesPerSec,
             double fraction)
{
    if (onProgress == nullptr) {
        return;
    }
    core::SpeedTestProgress progress;
    progress.phase = phase;
    progress.bytesPerSec = bytesPerSec;
    progress.fraction = std::clamp(fraction, 0.0, 1.0);
    onProgress(progress);
}

/// 延迟：同一文件连续取 kLatencySamples 次，取最小值（连接复用后接近真实 RTT）。
core::Metric<double> measureLatency(HINTERNET session, const Target &target, const CancelFn &isCancelled,
                                    bool *cancelled)
{
    std::vector<double> samples;
    samples.reserve(kLatencySamples);

    for (int i = 0; i < kLatencySamples; ++i) {
        if (isCancelRequested(isCancelled)) {
            *cancelled = true;
            break;
        }

        HttpRequest request(session, target, L"GET");
        if (!request.isValid()) {
            return core::Metric<double>::unavailable(QStringLiteral("无法建立连接"));
        }

        QElapsedTimer timer;
        timer.start();
        if (!request.send()) {
            return core::Metric<double>::unavailable(errorText("延迟探测发送失败", GetLastError()));
        }
        if (!request.receiveResponse()) {
            return core::Metric<double>::unavailable(errorText("延迟探测无响应", GetLastError()));
        }

        const DWORD status = request.statusCode();
        if (status < 200 || status >= 400) {
            return core::Metric<double>::unavailable(
                QStringLiteral("测速服务器返回 HTTP %1").arg(status));
        }
        samples.push_back(static_cast<double>(timer.nsecsElapsed()) / 1e6);
    }

    if (*cancelled) {
        return core::Metric<double>::unavailable(QStringLiteral("已取消"));
    }
    if (samples.empty()) {
        return core::Metric<double>::unavailable(QStringLiteral("测速服务器无响应"));
    }

    return core::Metric<double>::available(*std::min_element(samples.begin(), samples.end()));
}

/// 下行：限时读取大文件，慢启动后取稳态速率。
core::Metric<double> measureDownload(HINTERNET session, const Target &target, const CancelFn &isCancelled,
                                     bool *cancelled, const ProgressFn &onProgress)
{
    HttpRequest request(session, target, L"GET");
    if (!request.isValid()) {
        return core::Metric<double>::unavailable(QStringLiteral("无法建立连接"));
    }
    if (!request.send()) {
        return core::Metric<double>::unavailable(errorText("下载请求发送失败", GetLastError()));
    }
    if (!request.receiveResponse()) {
        return core::Metric<double>::unavailable(errorText("下载无响应", GetLastError()));
    }

    const DWORD status = request.statusCode();
    if (status != 0 && status != 200) {
        return core::Metric<double>::unavailable(QStringLiteral("测速服务器返回 HTTP %1").arg(status));
    }

    core::ThroughputMeter meter;
    QElapsedTimer clock;
    clock.start();

    qint64 total = 0;
    qint64 lastReportMs = -kProgressIntervalMs;
    std::vector<char> buffer;
    DWORD read = 0;

    while (true) {
        if (isCancelRequested(isCancelled)) {
            *cancelled = true;
            break;
        }

        const qint64 elapsed = clock.elapsed();
        if (elapsed >= kPhaseBudgetMs || total >= kDownloadCapBytes) {
            break;
        }
        if (!readChunk(request.handle(), &buffer, &read)) {
            break;   // 文件读完或连接中断
        }

        total += static_cast<qint64>(read);
        meter.observe(elapsed, total);

        if (elapsed - lastReportMs >= kProgressIntervalMs) {
            lastReportMs = elapsed;
            publish(onProgress, core::SpeedTestPhase::Download, meter.bytesPerSecond(),
                    static_cast<double>(elapsed) / static_cast<double>(kPhaseBudgetMs));
        }
    }

    if (*cancelled) {
        return core::Metric<double>::unavailable(QStringLiteral("已取消"));
    }
    if (total <= 0) {
        return core::Metric<double>::unavailable(QStringLiteral("未收到数据"));
    }

    return core::Metric<double>::available(meter.bytesPerSecond());
}

/// 多线程下载：kParallelConnections 条独立连接同时拉同一个文件，按合计字节/墙钟时间算速率。
/// 每条连接有自己的 WinHTTP 会话（句柄有线程亲和性），主线程只轮询聚合字节数。
core::Metric<double> measureParallelDownload(const Target &target, const CancelFn &isCancelled,
                                             bool *cancelled, const ProgressFn &onProgress)
{
    std::atomic<qint64> totalBytes{0};
    std::atomic<bool> stop{false};
    std::atomic<int> finishedWorkers{0};

    const auto worker = [&target, &totalBytes, &stop, &finishedWorkers]() {
        Session session;
        if (session.handle() == nullptr) {
            finishedWorkers.fetch_add(1);
            return;
        }

        HttpRequest request(session.handle(), target, L"GET");
        if (!request.isValid() || !request.send() || !request.receiveResponse()) {
            finishedWorkers.fetch_add(1);
            return;
        }
        const DWORD status = request.statusCode();
        if (status != 0 && status != 200) {
            finishedWorkers.fetch_add(1);
            return;
        }

        std::vector<char> buffer;
        DWORD read = 0;
        while (!stop.load(std::memory_order_relaxed)) {
            if (!readChunk(request.handle(), &buffer, &read)) {
                break;   // 文件读完或连接中断
            }
            totalBytes.fetch_add(static_cast<qint64>(read), std::memory_order_relaxed);
        }
        finishedWorkers.fetch_add(1);
    };

    std::vector<std::thread> threads;
    threads.reserve(static_cast<std::size_t>(kParallelConnections));
    for (int i = 0; i < kParallelConnections; ++i) {
        threads.emplace_back(worker);
    }

    core::ThroughputMeter meter;
    QElapsedTimer clock;
    clock.start();

    qint64 lastReportMs = -kProgressIntervalMs;
    while (clock.elapsed() < kPhaseBudgetMs
           && finishedWorkers.load() < kParallelConnections) {
        if (isCancelRequested(isCancelled)) {
            *cancelled = true;
            break;
        }

        QThread::msleep(static_cast<unsigned long>(kParallelPollMs));

        const qint64 elapsed = clock.elapsed();
        meter.observe(elapsed, totalBytes.load());
        if (elapsed - lastReportMs >= kProgressIntervalMs) {
            lastReportMs = elapsed;
            publish(onProgress, core::SpeedTestPhase::ParallelDownload, meter.bytesPerSecond(),
                    static_cast<double>(elapsed) / static_cast<double>(kPhaseBudgetMs));
        }
    }

    stop.store(true);
    for (auto &thread : threads) {
        thread.join();
    }

    if (*cancelled) {
        return core::Metric<double>::unavailable(QStringLiteral("已取消"));
    }

    const qint64 total = totalBytes.load();
    meter.observe(clock.elapsed(), total);
    if (total <= 0) {
        return core::Metric<double>::unavailable(QStringLiteral("多线程下载未收到数据"));
    }
    return core::Metric<double>::available(meter.bytesPerSecond());
}

/// 上行单次记录：一次“写满 N 字节 + 服务端应答”的端到端结果。
struct UploadRun {
    core::Metric<double> rate;
    qint64 elapsedMs = 0;
    bool ok = false;
};

/// 上行一次完整往返：向 Cloudflare POST 指定大小的随机数据，必须收到服务端应答才算完成，
/// 速率用端到端耗时计算（只数客户端写入会被发送缓冲抬高）。
UploadRun uploadOnce(HINTERNET session, const Target &target, qint64 bytes, const CancelFn &isCancelled,
                     bool *cancelled, const ProgressFn &onProgress)
{
    UploadRun run;
    HttpRequest request(session, target, L"POST");
    if (!request.isValid()) {
        run.rate = core::Metric<double>::unavailable(QStringLiteral("无法建立连接"));
        return run;
    }
    if (!request.send(bytes, L"Content-Type: application/octet-stream")) {
        run.rate = core::Metric<double>::unavailable(errorText("上传请求发送失败", GetLastError()));
        return run;
    }

    std::vector<char> chunk(static_cast<std::size_t>(kChunkBytes));
    QRandomGenerator::global()->fillRange(reinterpret_cast<quint32 *>(chunk.data()),
                                          static_cast<qsizetype>(chunk.size() / sizeof(quint32)));

    QElapsedTimer clock;
    clock.start();

    qint64 sent = 0;
    qint64 lastReportMs = -kProgressIntervalMs;
    while (sent < bytes) {
        if (isCancelRequested(isCancelled)) {
            *cancelled = true;
            run.rate = core::Metric<double>::unavailable(QStringLiteral("已取消"));
            return run;
        }
        if (clock.elapsed() >= kUploadDeadlineMs) {
            run.rate = core::Metric<double>::unavailable(QStringLiteral("上传超时（30 秒未完成）"));
            return run;
        }

        const DWORD todo = static_cast<DWORD>(std::min<qint64>(kChunkBytes, bytes - sent));
        DWORD written = 0;
        if (WinHttpWriteData(request.handle(), chunk.data(), todo, &written) == FALSE) {
            run.rate = core::Metric<double>::unavailable(errorText("上传中断", GetLastError()));
            return run;
        }
        sent += static_cast<qint64>(written);

        const qint64 elapsed = clock.elapsed();
        if (elapsed - lastReportMs >= kProgressIntervalMs) {
            lastReportMs = elapsed;
            publish(onProgress, core::SpeedTestPhase::Upload,
                    static_cast<double>(sent) * 1000.0 / static_cast<double>(std::max<qint64>(1, elapsed)),
                    static_cast<double>(sent) / static_cast<double>(bytes));
        }
    }

    // 服务端确认收到全部数据（此时端到端吞吐才是真实的）
    if (!request.receiveResponse()) {
        run.rate = core::Metric<double>::unavailable(errorText("上传未收到应答", GetLastError()));
        return run;
    }
    const DWORD status = request.statusCode();
    if (status < 200 || status >= 300) {
        run.rate = core::Metric<double>::unavailable(QStringLiteral("上传端点返回 HTTP %1").arg(status));
        return run;
    }

    run.elapsedMs = std::max<qint64>(1, clock.elapsed());
    run.rate = core::Metric<double>::available(static_cast<double>(bytes) * 1000.0 /
                                               static_cast<double>(run.elapsedMs));
    run.ok = true;
    return run;
}

core::Metric<double> measureUpload(HINTERNET session, const Target &target, const CancelFn &isCancelled,
                                   bool *cancelled, const ProgressFn &onProgress)
{
    const UploadRun probe = uploadOnce(session, target, kUploadProbeBytes, isCancelled, cancelled, onProgress);
    if (!probe.ok || probe.elapsedMs >= kUploadFastMs || *cancelled) {
        return probe.rate;
    }

    // 探针耗时很短（链路很快），用 16 MB 重测一次：固定小载荷会被握手与首包摊薄。
    const UploadRun full = uploadOnce(session, target, kUploadMaxBytes, isCancelled, cancelled, onProgress);
    return full.ok ? full.rate : probe.rate;
}

QString firstDetail(const core::SpeedTestReport &report)
{
    if (!report.latencyMs.detail.isEmpty()) {
        return report.latencyMs.detail;
    }
    if (!report.downloadBytesPerSec.detail.isEmpty()) {
        return report.downloadBytesPerSec.detail;
    }
    if (!report.parallelDownloadBytesPerSec.detail.isEmpty()) {
        return report.parallelDownloadBytesPerSec.detail;
    }
    return report.uploadBytesPerSec.detail;
}

} // namespace

core::SpeedTestReport SpeedTestRunner::run(
    const std::function<void(const core::SpeedTestProgress &)> &onProgress,
    const std::function<bool()> &isCancelled)
{
    core::SpeedTestReport report;

    Target latencyTarget;
    Target downloadTarget;
    Target uploadTarget;
    if (!parseTarget(kLatencyUrl, &latencyTarget) || !parseTarget(kDownloadUrl, &downloadTarget)
        || !parseTarget(kUploadUrl, &uploadTarget)) {
        report.error = QStringLiteral("测速端点配置无效");
        return report;
    }
    report.latencyHost = latencyTarget.display;
    report.uploadHost = uploadTarget.display;

    Session session;
    if (session.handle() == nullptr) {
        report.error = QStringLiteral("无法初始化 WinHTTP");
        return report;
    }

    bool cancelled = false;
    publish(onProgress, core::SpeedTestPhase::Latency, 0.0, 0.0);
    report.latencyMs = measureLatency(session.handle(), latencyTarget, isCancelled, &cancelled);

    if (!cancelled) {
        publish(onProgress, core::SpeedTestPhase::Download, 0.0, 0.0);
        report.downloadBytesPerSec =
            measureDownload(session.handle(), downloadTarget, isCancelled, &cancelled, onProgress);
    }

    if (!cancelled) {
        publish(onProgress, core::SpeedTestPhase::ParallelDownload, 0.0, 0.0);
        report.parallelDownloadBytesPerSec =
            measureParallelDownload(downloadTarget, isCancelled, &cancelled, onProgress);
    }

    if (!cancelled) {
        publish(onProgress, core::SpeedTestPhase::Upload, 0.0, 0.0);
        report.uploadBytesPerSec = measureUpload(session.handle(), uploadTarget, isCancelled, &cancelled, onProgress);
    }

    report.isCancelled = cancelled;
    if (!cancelled) {
        report.error = firstDetail(report);
    }
    publish(onProgress, core::SpeedTestPhase::Finished, 0.0, 1.0);
    return report;
}

} // namespace pulse::platform
