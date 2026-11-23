#include "ui/speedtest/SpeedTestDialog.h"

#include <QCloseEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include "core/speedtest/SpeedTestController.h"
#include "ui/widgets/BarMeter.h"
#include "ui/widgets/MetricTile.h"

namespace pulse::ui {
namespace {

QString phaseText(core::SpeedTestPhase phase)
{
    switch (phase) {
    case core::SpeedTestPhase::Idle: return QStringLiteral("准备中…");
    case core::SpeedTestPhase::Latency: return QStringLiteral("正在测量延迟…");
    case core::SpeedTestPhase::Download: return QStringLiteral("正在测下载…");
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
    if (!report.downloadMbps.detail.isEmpty()) {
        return report.downloadMbps.detail;
    }
    return report.uploadMbps.detail;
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
    setMinimumSize(480, 360);
    resize(520, 400);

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

    auto *tiles = new QHBoxLayout();
    tiles->setSpacing(12);
    m_latency = new MetricTile(QStringLiteral("延迟"), this);
    m_download = new MetricTile(QStringLiteral("下行"), this);
    m_upload = new MetricTile(QStringLiteral("上行"), this);
    tiles->addWidget(m_latency);
    tiles->addWidget(m_download);
    tiles->addWidget(m_upload);
    outer->addLayout(tiles);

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
    m_download->setValue(pending, QStringLiteral("Mbps"), 1);
    m_upload->setValue(pending, QStringLiteral("Mbps"), 1);
}

void SpeedTestDialog::applyProgress(const core::SpeedTestProgress &progress)
{
    m_status->setText(phaseText(progress.phase));
    m_progress->setValue(core::Metric<double>::available(progress.fraction));
}

void SpeedTestDialog::applyReport(const core::SpeedTestReport &report)
{
    setRunning(false);
    m_progress->setValue(core::Metric<double>::available(report.isCancelled ? 0.0 : 1.0));

    m_latency->setValue(report.latencyMs, QStringLiteral("ms"), 0);
    m_download->setValue(report.downloadMbps, QStringLiteral("Mbps"), 1);
    m_upload->setValue(report.uploadMbps, QStringLiteral("Mbps"), 1);

    if (!report.latencyHost.isEmpty() && !report.uploadHost.isEmpty()) {
        m_server->setText(QStringLiteral("延迟/下行：%1 · 上行：%2")
                              .arg(report.latencyHost, report.uploadHost));
    }

    if (report.isCancelled) {
        m_status->setText(QStringLiteral("已取消"));
        return;
    }

    const bool allUnavailable =
        !report.latencyMs.value.has_value() && !report.downloadMbps.value.has_value()
        && !report.uploadMbps.value.has_value();
    if (allUnavailable) {
        const QString detail = failureDetail(report);
        m_status->setText(detail.isEmpty() ? QStringLiteral("测速失败")
                                           : QStringLiteral("测速失败：%1").arg(detail));
        return;
    }

    const bool partial = !report.latencyMs.value.has_value()
                         || !report.downloadMbps.value.has_value()
                         || !report.uploadMbps.value.has_value();
    m_status->setText(partial ? QStringLiteral("完成（部分指标不可用，悬停 N/A 看原因）")
                              : QStringLiteral("完成"));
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

QString SpeedTestDialog::uploadText() const
{
    return m_upload->displayedValue();
}

QString SpeedTestDialog::statusText() const
{
    return m_status->text();
}

QString SpeedTestDialog::actionText() const
{
    return m_action->text();
}

} // namespace pulse::ui
