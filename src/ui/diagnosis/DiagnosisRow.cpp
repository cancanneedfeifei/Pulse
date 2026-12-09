#include "ui/diagnosis/DiagnosisRow.h"

#include <QGridLayout>
#include <QLabel>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

#include "ui/widgets/Spinner.h"

namespace pulse::ui {
namespace {

QString badgeText(core::DiagnosisStatus status)
{
    switch (status) {
    case core::DiagnosisStatus::Pass: return QStringLiteral("✓");
    case core::DiagnosisStatus::Warn: return QStringLiteral("!");
    case core::DiagnosisStatus::Fail: return QStringLiteral("×");
    case core::DiagnosisStatus::Skip: return QStringLiteral("–");
    case core::DiagnosisStatus::Unknown: break;
    }
    return QStringLiteral("·");
}

QString stateName(core::DiagnosisStatus status)
{
    switch (status) {
    case core::DiagnosisStatus::Pass: return QStringLiteral("pass");
    case core::DiagnosisStatus::Warn: return QStringLiteral("warn");
    case core::DiagnosisStatus::Fail: return QStringLiteral("fail");
    case core::DiagnosisStatus::Skip: return QStringLiteral("skip");
    case core::DiagnosisStatus::Unknown: break;
    }
    return QStringLiteral("unknown");
}

void refreshStyle(QWidget *widget)
{
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    widget->update();
}

} // namespace

DiagnosisRow::DiagnosisRow(core::DiagnosisCheck check, QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("diagnosisRow"));
    setAttribute(Qt::WA_StyledBackground, true);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(14, 8, 14, 8);
    outer->setSpacing(4);

    auto *head = new QGridLayout();
    head->setContentsMargins(0, 0, 0, 0);
    head->setHorizontalSpacing(10);
    head->setVerticalSpacing(2);

    m_badge = new QLabel(this);
    m_badge->setObjectName(QStringLiteral("diagnosisBadge"));
    m_badge->setAlignment(Qt::AlignCenter);
    m_badge->setFixedSize(20, 20);
    head->addWidget(m_badge, 0, 0, 2, 1);

    auto *title = new QLabel(core::diagnosisCheckTitle(check), this);
    title->setObjectName(QStringLiteral("diagnosisRowTitle"));
    head->addWidget(title, 0, 1);

    m_summary = new QLabel(QStringLiteral("待检"), this);
    m_summary->setObjectName(QStringLiteral("diagnosisRowSummary"));
    m_summary->setWordWrap(true);
    head->addWidget(m_summary, 1, 1);

    m_spinner = new Spinner(this);
    m_spinner->setObjectName(QStringLiteral("diagnosisSpinner"));
    head->addWidget(m_spinner, 0, 2, Qt::AlignRight | Qt::AlignVCenter);

    m_toggle = new QToolButton(this);
    m_toggle->setObjectName(QStringLiteral("diagnosisDetailToggle"));
    m_toggle->setText(QStringLiteral("明细"));
    m_toggle->setCheckable(true);
    m_toggle->setCursor(Qt::PointingHandCursor);
    m_toggle->setVisible(false);
    head->addWidget(m_toggle, 1, 2, Qt::AlignRight | Qt::AlignVCenter);
    head->setColumnStretch(1, 1);

    outer->addLayout(head);

    m_detail = new QLabel(this);
    m_detail->setObjectName(QStringLiteral("diagnosisRowDetail"));
    m_detail->setWordWrap(true);
    m_detail->setVisible(false);
    m_detail->setContentsMargins(30, 0, 0, 0);
    outer->addWidget(m_detail);

    connect(m_toggle, &QToolButton::toggled, this, [this](bool checked) {
        m_detail->setVisible(checked && m_hasDetail);
    });

    setStatus(core::DiagnosisStatus::Unknown);
}

void DiagnosisRow::setResult(const core::DiagnosisItem &item)
{
    setRunning(false);
    setStatus(item.status);
    m_summary->setText(item.summary.isEmpty() ? core::diagnosisStatusName(item.status) : item.summary);
    m_detail->setText(item.details.join(QLatin1Char('\n')));
    m_hasDetail = !item.details.isEmpty();
    m_toggle->setVisible(m_hasDetail);
    if (!m_hasDetail) {
        m_toggle->setChecked(false);
        m_detail->setVisible(false);
    }
    m_detail->setVisible(m_hasDetail && m_toggle->isChecked());
}

void DiagnosisRow::reset()
{
    setRunning(false);
    setStatus(core::DiagnosisStatus::Unknown);
    m_summary->setText(QStringLiteral("待检"));
    m_detail->clear();
    m_detail->setVisible(false);
    m_hasDetail = false;
    m_toggle->setChecked(false);
    m_toggle->setVisible(false);
}

void DiagnosisRow::setRunning(bool running)
{
    if (m_running == running) {
        return;
    }
    m_running = running;

    m_spinner->setVisible(running);
    if (running) {
        // 进行中不显示上一轮结论，避免「正在检测…」和旧结果同时出现。
        m_summary->setText(QStringLiteral("正在检测…"));
        m_detail->setVisible(false);
        m_toggle->setVisible(false);
        setStatus(core::DiagnosisStatus::Unknown);
    }
    refreshRowStyle();
}

bool DiagnosisRow::isRunning() const
{
    return m_running;
}

void DiagnosisRow::refreshRowStyle()
{
    setProperty("running", m_running);
    style()->unpolish(this);
    style()->polish(this);
    update();
}

QString DiagnosisRow::summaryText() const
{
    return m_summary->text();
}

QString DiagnosisRow::detailText() const
{
    return m_detail->text();
}

bool DiagnosisRow::isDetailVisible() const
{
    return m_detail->isVisible();
}

void DiagnosisRow::setStatus(core::DiagnosisStatus status)
{
    const QString state = stateName(status);
    m_badge->setText(badgeText(status));
    m_badge->setProperty("state", state);
    m_summary->setProperty("state", state);
    refreshStyle(m_badge);
    refreshStyle(m_summary);
}

} // namespace pulse::ui
