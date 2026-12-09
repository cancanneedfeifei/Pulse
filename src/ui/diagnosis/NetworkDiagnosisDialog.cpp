#include "ui/diagnosis/NetworkDiagnosisDialog.h"

#include <QCloseEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include "core/net/DiagnosisController.h"
#include "ui/diagnosis/DiagnosisRow.h"
#include "ui/widgets/BarMeter.h"

namespace pulse::ui {
namespace {

const core::DiagnosisCheck kChecks[] = {
    core::DiagnosisCheck::Connectivity,
    core::DiagnosisCheck::WlanQuality,
    core::DiagnosisCheck::Protocol,
    core::DiagnosisCheck::Dns,
    core::DiagnosisCheck::BackgroundTraffic,
    core::DiagnosisCheck::AppConnectivity,
};

constexpr int kCheckCount = static_cast<int>(sizeof(kChecks) / sizeof(kChecks[0]));

QString overallText(const core::DiagnosisReport &report)
{
    const core::DiagnosisStatus worst = report.worstStatus();
    switch (worst) {
    case core::DiagnosisStatus::Fail:
        return QStringLiteral("诊断完成：发现问题，见下方标红项");
    case core::DiagnosisStatus::Warn:
        return QStringLiteral("诊断完成：基本正常，有需要留意的项目");
    case core::DiagnosisStatus::Pass:
        return QStringLiteral("诊断完成：六项全部正常");
    case core::DiagnosisStatus::Skip:
        return QStringLiteral("诊断完成：部分检查在当前环境下不适用");
    case core::DiagnosisStatus::Unknown:
        break;
    }
    return QStringLiteral("诊断完成");
}

} // namespace

NetworkDiagnosisDialog::NetworkDiagnosisDialog(core::DiagnosisController *controller, QWidget *parent)
    : QDialog(parent)
    , m_controller(controller)
{
    setObjectName(QStringLiteral("diagnosisDialog"));
    setWindowTitle(QStringLiteral("网络诊断"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    setAttribute(Qt::WA_StyledBackground, true);
    setMinimumSize(680, 620);
    resize(720, 720);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(24, 22, 24, 20);
    outer->setSpacing(14);

    auto *title = new QLabel(QStringLiteral("网络诊断"), this);
    title->setObjectName(QStringLiteral("diagnosisTitle"));
    outer->addWidget(title);

    auto *subtitle = new QLabel(
        QStringLiteral("只读检查，不修改系统设置；诊断期间会短暂占用网络（少量 ICMP 与几次连接测试）"),
        this);
    subtitle->setObjectName(QStringLiteral("diagnosisSubtitle"));
    subtitle->setWordWrap(true);
    outer->addWidget(subtitle);

    auto *list = new QWidget(this);
    list->setObjectName(QStringLiteral("diagnosisList"));
    auto *listLayout = new QVBoxLayout(list);
    listLayout->setContentsMargins(0, 0, 0, 0);
    listLayout->setSpacing(8);
    for (core::DiagnosisCheck check : kChecks) {
        auto *row = new DiagnosisRow(check, list);
        m_rows.append(row);
        m_rowTitles.append(core::diagnosisCheckTitle(check));
        listLayout->addWidget(row);
    }
    listLayout->addStretch(1);

    auto *scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("diagnosisScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(list);
    scroll->setMinimumHeight(280);   // 窗口再矮也能滚动，底部按钮不会被挤出可视区
    outer->addWidget(scroll, 1);

    m_progress = new BarMeter(this);
    m_progress->setObjectName(QStringLiteral("diagnosisProgress"));
    m_progress->setMax(1.0);
    m_progress->setValue(core::Metric<double>::available(0.0));
    outer->addWidget(m_progress);

    m_status = new QLabel(QStringLiteral("尚未开始"), this);
    m_status->setObjectName(QStringLiteral("diagnosisStatus"));
    m_status->setWordWrap(true);
    outer->addWidget(m_status);

    auto *buttons = new QHBoxLayout();
    buttons->setSpacing(10);
    buttons->addStretch(1);

    auto *close = new QPushButton(QStringLiteral("关闭"), this);
    close->setObjectName(QStringLiteral("diagnosisCloseButton"));
    close->setCursor(Qt::PointingHandCursor);
    connect(close, &QPushButton::clicked, this, &QDialog::close);
    buttons->addWidget(close);

    m_action = new QPushButton(QStringLiteral("开始诊断"), this);
    m_action->setObjectName(QStringLiteral("diagnosisActionButton"));
    m_action->setCursor(Qt::PointingHandCursor);
    m_action->setDefault(true);
    m_action->setEnabled(m_controller != nullptr);
    connect(m_action, &QPushButton::clicked, this, &NetworkDiagnosisDialog::startOrCancel);
    buttons->addWidget(m_action);

    outer->addLayout(buttons);

    if (m_controller != nullptr) {
        connect(m_controller, &core::DiagnosisController::itemStarted, this,
                &NetworkDiagnosisDialog::applyItemStarted);
        connect(m_controller, &core::DiagnosisController::itemReady, this, &NetworkDiagnosisDialog::applyItem);
        connect(m_controller, &core::DiagnosisController::progress, this, &NetworkDiagnosisDialog::applyProgress);
        connect(m_controller, &core::DiagnosisController::finished, this, &NetworkDiagnosisDialog::applyReport);
        connect(m_controller, &core::DiagnosisController::cancelled, this, &NetworkDiagnosisDialog::applyCancelled);
    }
}

void NetworkDiagnosisDialog::startOrCancel()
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
    resetRows();
    m_progress->setValue(core::Metric<double>::available(0.0));
    m_status->setText(QStringLiteral("开始检查…"));
    setRunning(true);
    m_controller->start();
}

void NetworkDiagnosisDialog::applyItemStarted(int index)
{
    if (index < 0 || index >= m_rows.size()) {
        return;
    }
    m_rows.at(index)->setRunning(true);
    m_progress->setValue(core::Metric<double>::available(static_cast<double>(index) / m_rows.size()));
    m_status->setText(QStringLiteral("正在检查（%1/%2）· %3")
                          .arg(index + 1)
                          .arg(m_rows.size())
                          .arg(m_rowTitles.value(index)));
}

void NetworkDiagnosisDialog::applyItem(int index, const core::DiagnosisItem &item)
{
    if (index < 0 || index >= m_rows.size()) {
        return;
    }
    m_rows.at(index)->setResult(item);
}

void NetworkDiagnosisDialog::applyProgress(int finished, int total)
{
    if (total <= 0) {
        return;
    }
    const double fraction = static_cast<double>(finished) / static_cast<double>(total);
    m_progress->setValue(core::Metric<double>::available(fraction));
    m_status->setText(QStringLiteral("正在检查（%1/%2）…").arg(finished).arg(total));
}

void NetworkDiagnosisDialog::applyReport(const core::DiagnosisReport &report)
{
    setRunning(false);
    m_progress->setValue(core::Metric<double>::available(1.0));

    for (int index = 0; index < m_rows.size(); ++index) {
        if (index < report.items.size()) {
            m_rows.at(index)->setResult(report.items.at(index));
        }
    }
    m_status->setText(overallText(report));
}

void NetworkDiagnosisDialog::applyCancelled()
{
    setRunning(false);
    m_status->setText(QStringLiteral("已取消（已完成的检查结果保留）"));
}

void NetworkDiagnosisDialog::closeEvent(QCloseEvent *event)
{
    if (m_running && m_controller != nullptr) {
        m_controller->cancel();
    }
    QDialog::closeEvent(event);
}

void NetworkDiagnosisDialog::resetRows()
{
    for (DiagnosisRow *row : m_rows) {
        row->reset();
    }
}

void NetworkDiagnosisDialog::setRunning(bool running)
{
    m_running = running;
    m_action->setText(running ? QStringLiteral("取消") : QStringLiteral("重新诊断"));
    m_action->setEnabled(m_controller != nullptr);
    if (!running) {
        // 取消或异常结束时，残留的转圈动画必须收掉。
        for (DiagnosisRow *row : m_rows) {
            row->setRunning(false);
        }
    }
}

int NetworkDiagnosisDialog::rowCount() const
{
    return m_rows.size();
}

QString NetworkDiagnosisDialog::rowSummary(int index) const
{
    if (index < 0 || index >= m_rows.size()) {
        return QString();
    }
    return m_rows.at(index)->summaryText();
}

QString NetworkDiagnosisDialog::statusText() const
{
    return m_status->text();
}

QString NetworkDiagnosisDialog::actionText() const
{
    return m_action->text();
}

} // namespace pulse::ui
