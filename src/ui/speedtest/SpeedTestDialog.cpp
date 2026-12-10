#include "ui/speedtest/SpeedTestDialog.h"

#include <QCloseEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTime>
#include <QVBoxLayout>

#include "core/format/UnitFormat.h"
#include "core/speedtest/SpeedTestController.h"
#include "ui/widgets/BarMeter.h"
#include "ui/widgets/MetricTile.h"

namespace pulse::ui {
namespace {

/// 基础单位是 B/s；MB/s 只通过 core::format 换算（1 MB = 1024 KB）。
core::Metric<double> asMegabytesPerSecond(const core::Metric<double> &bytesPerSec)
{
    if (!bytesPerSec.value.has_value()) {
        return bytesPerSec;   // 保留 N/A 与原因
    }
    auto metric = core::Metric<double>::available(
        core::splitMegabytesPerSecond(*bytesPerSec.value).value);
    metric.detail = bytesPerSec.detail;
    return metric;
}

QString rateText(double bytesPerSec)
{
    const core::UnitValue rate = core::splitMegabytesPerSecond(bytesPerSec);
    return QStringLiteral("%1 %2").arg(QString::number(rate.value, 'f', rate.decimals), rate.unit);
}

QString phaseText(core::SpeedTestPhase phase)
{
    switch (phase) {
    case core::SpeedTestPhase::Idle: return QStringLiteral("准备中…");
    case core::SpeedTestPhase::Latency: return QStringLiteral("正在测量延迟…");
    case core::SpeedTestPhase::Download: return QStringLiteral("正在测下载…");
    case core::SpeedTestPhase::ParallelDownload: return QStringLiteral("正在测多线程下载…");
    case core::SpeedTestPhase::Upload: return QStringLiteral("正在测上传…");
    case core::SpeedTestPhase::Finished: return QStringLiteral("正在汇总…");
    }
    return QString();
}

/// 三项全部不可用时才算整体失败；部分失败照常展示其它结果。
QString failureDetail(const core::SpeedTestReport &report)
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

SpeedTestDialog::SpeedTestDialog(core::SpeedTestController *controller, QWidget *parent)
    : QDialog(parent)
    , m_controller(controller)
{
    setObjectName(QStringLiteral("speedTestDialog"));
    setWindowTitle(QStringLiteral("网络测速"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    setAttribute(Qt::WA_StyledBackground, true);
    setMinimumSize(560, 470);
    resize(640, 520);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(24, 22, 24, 20);
    outer->setSpacing(14);

    auto *title = new QLabel(QStringLiteral("网络测速"), this);
    title->setObjectName(QStringLiteral("speedTestTitle"));
    outer->addWidget(title);

    auto *subtitle = new QLabel(
        QStringLiteral("下行与延迟：npmmirror CDN（国内） · 上行：Cloudflare（国际线路，仅供参考）"),
        this);
    subtitle->setObjectName(QStringLiteral("speedTestSubtitle"));
    subtitle->setWordWrap(true);
    outer->addWidget(subtitle);

    // 2×2 网格：行内 4 列时 "25.37 MB/s" 这类宽数值会被卡片裁掉
    auto *tiles = new QGridLayout();
    tiles->setSpacing(12);
    m_latency = new MetricTile(QStringLiteral("延迟"), this);
    m_download = new MetricTile(QStringLiteral("下行"), this);
    m_upload = new MetricTile(QStringLiteral("上行"), this);
    m_parallel = new MetricTile(QStringLiteral("多线程下载"), this);
    tiles->addWidget(m_latency, 0, 0);
    tiles->addWidget(m_download, 0, 1);
    tiles->addWidget(m_upload, 1, 0);
    tiles->addWidget(m_parallel, 1, 1);
    outer->addLayout(tiles);

    // 测速过程中的实时速率（下行/上行阶段各自刷新）
    m_live = new QLabel(QString(), this);
    m_live->setObjectName(QStringLiteral("speedTestLive"));
    outer->addWidget(m_live);

    m_progress = new BarMeter(this);
    m_progress->setObjectName(QStringLiteral("speedTestProgress"));
    m_progress->setMax(1.0);
    m_progress->setValue(core::Metric<double>::available(0.0));
    outer->addWidget(m_progress);

    m_status = new QLabel(QStringLiteral("尚未开始"), this);
    m_status->setObjectName(QStringLiteral("speedTestStatus"));
    outer->addWidget(m_status);

    m_server = new QLabel(QStringLiteral("延迟/下行：cdn.npmmirror.com · 上行：speed.cloudflare.com"), this);
    m_server->setObjectName(QStringLiteral("speedTestServer"));
    m_server->setWordWrap(true);
    outer->addWidget(m_server);

    // 本次会话最近 5 次结果：用来判断"是不是一次比一次慢"
    m_history = new QLabel(this);
    m_history->setObjectName(QStringLiteral("speedTestHistory"));
    m_history->setWordWrap(true);
    m_history->hide();
    outer->addWidget(m_history);

    outer->addStretch(1);

    auto *buttons = new QHBoxLayout();
    buttons->setSpacing(10);
    buttons->addStretch(1);

    auto *close = new QPushButton(QStringLiteral("关闭"), this);
    close->setObjectName(QStringLiteral("speedTestCloseButton"));
    close->setCursor(Qt::PointingHandCursor);
    connect(close, &QPushButton::clicked, this, &QDialog::close);
    buttons->addWidget(close);

    m_action = new QPushButton(QStringLiteral("开始测速"), this);
    m_action->setObjectName(QStringLiteral("speedTestActionButton"));
    m_action->setCursor(Qt::PointingHandCursor);
    m_action->setDefault(true);
    m_action->setEnabled(m_controller != nullptr);
    connect(m_action, &QPushButton::clicked, this, &SpeedTestDialog::startOrStop);
    buttons->addWidget(m_action);

    outer->addLayout(buttons);

    if (m_controller != nullptr) {
        connect(m_controller, &core::SpeedTestController::progress, this, &SpeedTestDialog::applyProgress);
        connect(m_controller, &core::SpeedTestController::finished, this, &SpeedTestDialog::applyReport);
    }
}

void SpeedTestDialog::startOrStop()
{
    if (m_controller == nullptr) {
        return;
    }

    if (m_running) {
        m_controller->cancel();
        m_status->setText(QStringLiteral("正在取消…"));
        m_action->setEnabled(false);
        return;
    }

    resetResults();
    m_progress->setValue(core::Metric<double>::available(0.0));
    m_status->setText(phaseText(core::SpeedTestPhase::Idle));
    m_controller->start();
    setRunning(true);
}

void SpeedTestDialog::resetResults()
{
    const core::Metric<double> pending = core::Metric<double>::loading();
    m_latency->setValue(pending, QStringLiteral("ms"), 0);
    m_download->setValue(pending, QStringLiteral("MB/s"), 2);
    m_upload->setValue(pending, QStringLiteral("MB/s"), 2);
    m_parallel->setValue(pending, QStringLiteral("MB/s"), 2);
    m_live->clear();
}

void SpeedTestDialog::applyProgress(const core::SpeedTestProgress &progress)
{
    m_status->setText(phaseText(progress.phase));
    m_progress->setValue(core::Metric<double>::available(progress.fraction));

    if (progress.phase == core::SpeedTestPhase::Download) {
        m_live->setText(QStringLiteral("实时下载 %1").arg(rateText(progress.bytesPerSec)));
    } else if (progress.phase == core::SpeedTestPhase::ParallelDownload) {
        m_live->setText(QStringLiteral("实时多线程下载 %1").arg(rateText(progress.bytesPerSec)));
    } else if (progress.phase == core::SpeedTestPhase::Upload) {
        m_live->setText(QStringLiteral("实时上传 %1").arg(rateText(progress.bytesPerSec)));
    } else {
        m_live->clear();
    }
}

void SpeedTestDialog::applyReport(const core::SpeedTestReport &report)
{
    setRunning(false);
    m_progress->setValue(core::Metric<double>::available(report.isCancelled ? 0.0 : 1.0));

    m_latency->setValue(report.latencyMs, QStringLiteral("ms"), 0);
    m_download->setValue(asMegabytesPerSecond(report.downloadBytesPerSec), QStringLiteral("MB/s"), 2);
    m_upload->setValue(asMegabytesPerSecond(report.uploadBytesPerSec), QStringLiteral("MB/s"), 2);
    m_parallel->setValue(asMegabytesPerSecond(report.parallelDownloadBytesPerSec),
                         QStringLiteral("MB/s"), 2);
    m_live->clear();

    if (!report.latencyHost.isEmpty() && !report.uploadHost.isEmpty()) {
        m_server->setText(QStringLiteral("延迟/下行：%1 · 上行：%2")
                              .arg(report.latencyHost, report.uploadHost));
    }

    if (report.isCancelled) {
        m_status->setText(QStringLiteral("已取消"));
        return;
    }

    const bool allUnavailable =
        !report.latencyMs.value.has_value() && !report.downloadBytesPerSec.value.has_value()
        && !report.parallelDownloadBytesPerSec.value.has_value()
        && !report.uploadBytesPerSec.value.has_value();
    if (allUnavailable) {
        const QString detail = failureDetail(report);
        m_status->setText(detail.isEmpty() ? QStringLiteral("测速失败")
                                           : QStringLiteral("测速失败：%1").arg(detail));
        return;
    }

    const bool partial = !report.latencyMs.value.has_value()
                         || !report.downloadBytesPerSec.value.has_value()
                         || !report.parallelDownloadBytesPerSec.value.has_value()
                         || !report.uploadBytesPerSec.value.has_value();
    m_status->setText(partial ? QStringLiteral("完成（部分指标不可用，悬停 N/A 看原因）")
                              : QStringLiteral("完成"));
    appendHistory(report);
}

void SpeedTestDialog::appendHistory(const core::SpeedTestReport &report)
{
    // 只保留有效结果：取消与整体失败不进历史，否则"一次比一次慢"无从比较
    const bool hasAny = report.latencyMs.value.has_value()
                        || report.downloadBytesPerSec.value.has_value()
                        || report.parallelDownloadBytesPerSec.value.has_value()
                        || report.uploadBytesPerSec.value.has_value();
    if (report.isCancelled || !hasAny) {
        return;
    }

    QStringList parts;
    if (const auto &down = report.downloadBytesPerSec.value) {
        parts << QStringLiteral("↓ %1").arg(rateText(*down));
    }
    if (const auto &up = report.uploadBytesPerSec.value) {
        parts << QStringLiteral("↑ %1").arg(rateText(*up));
    }
    if (const auto &latency = report.latencyMs.value) {
        parts << QStringLiteral("%1 ms").arg(QString::number(*latency, 'f', 0));
    }

    m_recentLines.push_back(
        QStringLiteral("%1   %2").arg(QTime::currentTime().toString(QStringLiteral("HH:mm")),
                                      parts.join(QStringLiteral(" · "))));
    while (m_recentLines.size() > 5) {
        m_recentLines.pop_front();
    }
    refreshHistoryLabel();
}

void SpeedTestDialog::refreshHistoryLabel()
{
    if (m_recentLines.empty()) {
        m_history->clear();
        m_history->hide();
        return;
    }

    QStringList lines;
    lines.reserve(static_cast<int>(m_recentLines.size()));
    for (const auto &line : m_recentLines) {
        lines << line;
    }

    m_history->setText(QStringLiteral("本次会话最近 %1 次\n%2")
                           .arg(m_recentLines.size())
                           .arg(lines.join(QStringLiteral("\n"))));
    m_history->show();
}

void SpeedTestDialog::setRunning(bool running)
{
    m_running = running;
    m_action->setText(running ? QStringLiteral("停止") : QStringLiteral("再次测速"));
    m_action->setEnabled(m_controller != nullptr);
}

void SpeedTestDialog::closeEvent(QCloseEvent *event)
{
    if (m_running && m_controller != nullptr) {
        m_controller->cancel();
        m_status->setText(QStringLiteral("正在取消…"));
    }
    QDialog::closeEvent(event);
}

QString SpeedTestDialog::latencyText() const
{
    return m_latency->displayedValue();
}

QString SpeedTestDialog::downloadText() const
{
    return m_download->displayedValue();
}

QString SpeedTestDialog::parallelText() const
{
    return m_parallel->displayedValue();
}

QString SpeedTestDialog::uploadText() const
{
    return m_upload->displayedValue();
}

QString SpeedTestDialog::statusText() const
{
    return m_status->text();
}

QString SpeedTestDialog::liveText() const
{
    return m_live->text();
}

QString SpeedTestDialog::actionText() const
{
    return m_action->text();
}

QString SpeedTestDialog::historyText() const
{
    return m_history->text();
}

} // namespace pulse::ui
