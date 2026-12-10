#include <QtTest>

#include <QLabel>
#include <QPushButton>

#include "core/speedtest/SpeedTestController.h"
#include "core/speedtest/ThroughputMeter.h"
#include "ui/pages/NetworkPage.h"
#include "ui/speedtest/SpeedTestDialog.h"

namespace {

/// 测试替身：记录 start/cancel，并允许手动发进度与结果（直接发基类信号）。
class FakeSpeedTestController : public pulse::core::SpeedTestController
{
public:
    explicit FakeSpeedTestController(QObject *parent = nullptr)
        : SpeedTestController(parent)
    {
    }

    void start() override
    {
        ++startCount;
        m_running = true;
    }
    void cancel() override { ++cancelCount; }
    bool isRunning() const override { return m_running; }

    void sendProgress(const pulse::core::SpeedTestProgress &value) { emit progress(value); }
    void sendReport(const pulse::core::SpeedTestReport &value)
    {
        m_running = false;
        emit finished(value);
    }

    int startCount = 0;
    int cancelCount = 0;

private:
    bool m_running = false;
};

} // namespace

class TestSpeedTest : public QObject
{
    Q_OBJECT

private slots:
    void throughputMeterSkipsWarmup();
    void throughputMeterFallsBackWithoutWarmup();
    void dialogStartsInNaState();
    void dialogStartsAndShowsProgress();
    void dialogShowsResults();
    void dialogCancelAndCancelledReport();
    void dialogKeepsRecentRunHistory();
    void dialogHistoryCapsAtFive();
    void dialogHistorySkipsCancelledRuns();
    void networkPageHasSpeedTestEntry();
};

void TestSpeedTest::throughputMeterSkipsWarmup()
{
    pulse::core::ThroughputMeter meter(1000);
    meter.observe(0, 0);
    meter.observe(500, 1000);
    QVERIFY2(!meter.reachedWarmup(), "1000 ms 前不应该进入稳态");

    meter.observe(1200, 2000);   // 进入稳态基准
    QVERIFY(meter.reachedWarmup());

    meter.observe(2200, 3000);   // 稳态 1 s 内传了 1000 B
    QCOMPARE(meter.bytesPerSecond(), 1000.0);
}

void TestSpeedTest::throughputMeterFallsBackWithoutWarmup()
{
    pulse::core::ThroughputMeter meter(5000);
    meter.observe(0, 0);
    meter.observe(1000, 2000);
    QVERIFY(!meter.reachedWarmup());
    QCOMPARE(meter.bytesPerSecond(), 2000.0);   // 全程平均

    pulse::core::ThroughputMeter empty(1000);
    QCOMPARE(empty.bytesPerSecond(), 0.0);
}

void TestSpeedTest::dialogStartsInNaState()
{
    FakeSpeedTestController fake;
    pulse::ui::SpeedTestDialog dialog(&fake);

    QCOMPARE(dialog.latencyText(), QStringLiteral("N/A"));
    QCOMPARE(dialog.downloadText(), QStringLiteral("N/A"));
    QCOMPARE(dialog.uploadText(), QStringLiteral("N/A"));
    QCOMPARE(dialog.statusText(), QStringLiteral("尚未开始"));
    QCOMPARE(dialog.actionText(), QStringLiteral("开始测速"));
    QVERIFY(!dialog.isRunning());
}

void TestSpeedTest::dialogStartsAndShowsProgress()
{
    FakeSpeedTestController fake;
    pulse::ui::SpeedTestDialog dialog(&fake);

    auto *action = dialog.findChild<QPushButton *>(QStringLiteral("speedTestActionButton"));
    QVERIFY(action != nullptr);
    action->click();

    QCOMPARE(fake.startCount, 1);
    QVERIFY(dialog.isRunning());
    QCOMPARE(dialog.actionText(), QStringLiteral("停止"));
    QCOMPARE(dialog.statusText(), QStringLiteral("准备中…"));

    pulse::core::SpeedTestProgress progress;
    progress.phase = pulse::core::SpeedTestPhase::Download;
    progress.bytesPerSec = 5.0 * 1024.0 * 1024.0;
    progress.fraction = 0.4;
    fake.sendProgress(progress);
    QCOMPARE(dialog.statusText(), QStringLiteral("正在测下载…"));
    QCOMPARE(dialog.liveText(), QStringLiteral("实时下载 5.00 MB/s"));

    progress.phase = pulse::core::SpeedTestPhase::Upload;
    progress.bytesPerSec = 2.5 * 1024.0 * 1024.0;
    fake.sendProgress(progress);
    QCOMPARE(dialog.liveText(), QStringLiteral("实时上传 2.50 MB/s"));

    progress.phase = pulse::core::SpeedTestPhase::ParallelDownload;
    progress.bytesPerSec = 4.0 * 1024.0 * 1024.0;
    fake.sendProgress(progress);
    QCOMPARE(dialog.statusText(), QStringLiteral("正在测多线程下载…"));
    QCOMPARE(dialog.liveText(), QStringLiteral("实时多线程下载 4.00 MB/s"));
}

void TestSpeedTest::dialogShowsResults()
{
    FakeSpeedTestController fake;
    pulse::ui::SpeedTestDialog dialog(&fake);

    dialog.findChild<QPushButton *>(QStringLiteral("speedTestActionButton"))->click();

    pulse::core::SpeedTestReport report;
    report.latencyMs = pulse::core::Metric<double>::available(12.0);
    report.downloadBytesPerSec = pulse::core::Metric<double>::available(13.0 * 1024.0 * 1024.0);
    report.parallelDownloadBytesPerSec =
        pulse::core::Metric<double>::available(20.5 * 1024.0 * 1024.0);
    report.uploadBytesPerSec =
        pulse::core::Metric<double>::unavailable(QStringLiteral("上传端点未接受数据"));
    report.latencyHost = QStringLiteral("cdn.npmmirror.com");
    report.uploadHost = QStringLiteral("speed.cloudflare.com");
    fake.sendReport(report);

    QCOMPARE(dialog.latencyText(), QStringLiteral("12 ms"));
    QCOMPARE(dialog.downloadText(), QStringLiteral("13.00 MB/s"));
    QCOMPARE(dialog.parallelText(), QStringLiteral("20.50 MB/s"));
    QCOMPARE(dialog.uploadText(), QStringLiteral("N/A"));
    QVERIFY2(dialog.statusText().startsWith(QStringLiteral("完成")), "部分指标可用也算完成");
    QVERIFY(!dialog.isRunning());
    QCOMPARE(dialog.actionText(), QStringLiteral("再次测速"));
    QVERIFY2(dialog.liveText().isEmpty(), "结束后实时速率行应清空");
}

void TestSpeedTest::dialogCancelAndCancelledReport()
{
    FakeSpeedTestController fake;
    pulse::ui::SpeedTestDialog dialog(&fake);

    auto *action = dialog.findChild<QPushButton *>(QStringLiteral("speedTestActionButton"));
    action->click();
    action->click();   // 运行中再点 = 停止

    QCOMPARE(fake.cancelCount, 1);
    QCOMPARE(dialog.statusText(), QStringLiteral("正在取消…"));

    pulse::core::SpeedTestReport cancelled;
    cancelled.isCancelled = true;
    cancelled.latencyMs = pulse::core::Metric<double>::available(15.0);
    fake.sendReport(cancelled);

    QCOMPARE(dialog.statusText(), QStringLiteral("已取消"));
    QCOMPARE(dialog.downloadText(), QStringLiteral("N/A"));
    QCOMPARE(dialog.actionText(), QStringLiteral("再次测速"));
}

void TestSpeedTest::dialogKeepsRecentRunHistory()
{
    FakeSpeedTestController fake;
    pulse::ui::SpeedTestDialog dialog(&fake);

    auto *action = dialog.findChild<QPushButton *>(QStringLiteral("speedTestActionButton"));
    auto *history = dialog.findChild<QLabel *>(QStringLiteral("speedTestHistory"));
    QVERIFY2(history != nullptr, "测速窗口应有历史记录标签");
    QVERIFY2(history->isHidden(), "没有结果时历史标签不显示");

    for (int run = 0; run < 3; ++run) {
        action->click();
        pulse::core::SpeedTestReport report;
        report.latencyMs = pulse::core::Metric<double>::available(10.0 + run);
        report.downloadBytesPerSec = pulse::core::Metric<double>::available(10.0 * 1024.0 * 1024.0);
        report.uploadBytesPerSec = pulse::core::Metric<double>::available(1.0 * 1024.0 * 1024.0);
        report.latencyHost = QStringLiteral("cdn.npmmirror.com");
        fake.sendReport(report);
    }

    QVERIFY(!history->isHidden());
    const QString text = dialog.historyText();
    QVERIFY2(text.contains(QStringLiteral("最近 3 次")), qPrintable(text));
    QVERIFY2(text.contains(QStringLiteral("10.00 MB/s")), qPrintable(text));
}

void TestSpeedTest::dialogHistoryCapsAtFive()
{
    FakeSpeedTestController fake;
    pulse::ui::SpeedTestDialog dialog(&fake);
    auto *action = dialog.findChild<QPushButton *>(QStringLiteral("speedTestActionButton"));

    for (int run = 0; run < 7; ++run) {
        action->click();
        pulse::core::SpeedTestReport report;
        report.latencyMs = pulse::core::Metric<double>::available(10.0);
        report.downloadBytesPerSec = pulse::core::Metric<double>::available(1.0 * 1024.0 * 1024.0);
        fake.sendReport(report);
    }

    const QString text = dialog.historyText();
    QVERIFY2(text.contains(QStringLiteral("最近 5 次")), qPrintable(text));
    QCOMPARE(text.count(QStringLiteral("↓")), 5);
}

void TestSpeedTest::dialogHistorySkipsCancelledRuns()
{
    FakeSpeedTestController fake;
    pulse::ui::SpeedTestDialog dialog(&fake);
    auto *action = dialog.findChild<QPushButton *>(QStringLiteral("speedTestActionButton"));

    action->click();
    pulse::core::SpeedTestReport cancelled;
    cancelled.isCancelled = true;
    fake.sendReport(cancelled);

    QCOMPARE(dialog.historyText(), QString());
}

void TestSpeedTest::networkPageHasSpeedTestEntry()
{
    pulse::ui::NetworkPage page;
    auto *button = page.findChild<QPushButton *>(QStringLiteral("speedTestButton"));
    QVERIFY2(button != nullptr, "网络页必须有测速入口按钮");
    QVERIFY2(!button->isEnabled(), "未注入控制器前按钮应禁用");

    FakeSpeedTestController fake;
    page.setSpeedTestController(&fake);
    QVERIFY(button->isEnabled());

    button->click();
    auto *dialog = page.findChild<pulse::ui::SpeedTestDialog *>();
    QVERIFY2(dialog != nullptr, "点击入口应打开测速小窗口");
}

QTEST_MAIN(TestSpeedTest)
#include "tst_speedtest.moc"
