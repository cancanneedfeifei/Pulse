#include "ui/tray/TemperaturePopup.h"

#include <cmath>

#include <QDateTime>
#include <QFrame>
#include <QHideEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QShowEvent>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

namespace pulse::ui {
namespace {

constexpr qint64 kSnapshotStaleAfterMs = 3000;

struct TemperatureText {
    QString value;
    QString status;
    QString detail;
    bool isStale = false;
};

TemperatureText formatTemperature(const core::Metric<double> &metric,
                                  qint64 snapshotTimestampMs)
{
    if (!metric.value.has_value() || !std::isfinite(*metric.value)
        || (metric.status != core::DataStatus::Available
            && metric.status != core::DataStatus::Stale)) {
        const QString detail = metric.detail.isEmpty() && metric.value.has_value()
                                   ? TemperaturePopup::tr("温度数据无效")
                                   : metric.detail;
        return {QStringLiteral("N/A"), TemperaturePopup::tr("不可用"), detail};
    }

    const qint64 ageMs = QDateTime::currentMSecsSinceEpoch() - snapshotTimestampMs;
    const bool stale = metric.status == core::DataStatus::Stale
                       || snapshotTimestampMs <= 0
                       || ageMs < 0
                       || ageMs > kSnapshotStaleAfterMs;
    const QString value = QStringLiteral("%1 ℃")
                              .arg(QString::number(*metric.value, 'f', 0));
    if (stale) {
        const QString detail = metric.detail.isEmpty()
                                   ? TemperaturePopup::tr("快照数据已过期")
                                   : metric.detail + TemperaturePopup::tr(" · 快照数据已过期");
        return {value, TemperaturePopup::tr("已过期"), detail, true};
    }
    return {value, TemperaturePopup::tr("实时"), metric.detail, false};
}

void updateStatusLabel(QLabel *label, const QString &text, const QString &detail, bool stale)
{
    label->setText(text);
    label->setToolTip(detail);
    label->setProperty("stale", stale);
    label->style()->unpolish(label);
    label->style()->polish(label);
}

QFrame *makeTemperaturePanel(const QString &objectName, const QString &title,
                             const QString &subtitle, const QString &valueObjectName,
                             const QString &statusObjectName, QLabel **value,
                             QLabel **status, QWidget *parent)
{
    auto *panel = new QFrame(parent);
    panel->setObjectName(objectName);
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(5);

    auto *heading = new QHBoxLayout();
    heading->setContentsMargins(0, 0, 0, 0);
    heading->setSpacing(6);
    auto *titleLabel = new QLabel(title, panel);
    titleLabel->setObjectName(QStringLiteral("temperatureTitle"));
    heading->addWidget(titleLabel);
    auto *statusLabel = new QLabel(TemperaturePopup::tr("不可用"), panel);
    statusLabel->setObjectName(statusObjectName);
    statusLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    heading->addWidget(statusLabel, 1);

    auto *valueLabel = new QLabel(QStringLiteral("N/A"), panel);
    valueLabel->setObjectName(valueObjectName);
    auto *subtitleLabel = new QLabel(subtitle, panel);
    subtitleLabel->setObjectName(QStringLiteral("temperatureSubtitle"));

    layout->addLayout(heading);
    layout->addWidget(valueLabel);
    layout->addWidget(subtitleLabel);
    *value = valueLabel;
    *status = statusLabel;
    return panel;
}

} // namespace

TemperaturePopup::TemperaturePopup(QWidget *parent)
    : QWidget(parent, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
                          | Qt::WindowDoesNotAcceptFocus)
{
    setObjectName(QStringLiteral("temperaturePopup"));
    setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_TranslucentBackground, false);
    setFocusPolicy(Qt::NoFocus);
    setWindowTitle(tr("Pulse 温度"));

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(10, 10, 10, 10);
    outer->setSpacing(8);

    auto *header = new QHBoxLayout();
    header->setContentsMargins(4, 0, 4, 0);
    auto *brand = new QLabel(QStringLiteral("PULSE"), this);
    brand->setObjectName(QStringLiteral("temperatureBrand"));
    header->addWidget(brand);
    auto *caption = new QLabel(tr("硬件温度"), this);
    caption->setObjectName(QStringLiteral("temperatureCaption"));
    header->addWidget(caption, 1, Qt::AlignRight);
    outer->addLayout(header);

    auto *panels = new QHBoxLayout();
    panels->setContentsMargins(0, 0, 0, 0);
    panels->setSpacing(8);
    panels->addWidget(makeTemperaturePanel(
        QStringLiteral("cpuTemperaturePanel"), QStringLiteral("CPU"),
        tr("ACPI 热区"), QStringLiteral("cpuTemperatureValue"),
        QStringLiteral("cpuTemperatureStatus"), &m_cpuValue, &m_cpuStatus, this));
    panels->addWidget(makeTemperaturePanel(
        QStringLiteral("gpuTemperaturePanel"), QStringLiteral("GPU"),
        tr("主适配器"), QStringLiteral("gpuTemperatureValue"),
        QStringLiteral("gpuTemperatureStatus"), &m_gpuValue, &m_gpuStatus, this));
    outer->addLayout(panels);

    setMinimumSize(330, 142);
    setMaximumWidth(420);
    adjustSize();

    m_freshnessTimer = new QTimer(this);
    m_freshnessTimer->setObjectName(QStringLiteral("temperatureFreshnessTimer"));
    m_freshnessTimer->setInterval(1000);
    connect(m_freshnessTimer, &QTimer::timeout, this, &TemperaturePopup::refreshValues);
}

void TemperaturePopup::setSnapshot(const core::SystemSnapshot &snapshot)
{
    m_cpuTemperature = snapshot.cpu.temperatureC;
    m_snapshotTimestampMs = snapshot.timestampMs;

    const core::GpuInfo *primaryGpu = nullptr;
    for (const auto &gpu : snapshot.gpus) {
        if (gpu.isPrimary) {
            primaryGpu = &gpu;
            break;
        }
    }
    if (primaryGpu == nullptr && !snapshot.gpus.empty()) {
        primaryGpu = &snapshot.gpus.front();
    }
    m_gpuTemperature = primaryGpu == nullptr
                           ? core::Metric<double>::unavailable(tr("未检测到 GPU"))
                           : primaryGpu->temperatureC;
    refreshValues();
}

void TemperaturePopup::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    m_freshnessTimer->start();
}

void TemperaturePopup::hideEvent(QHideEvent *event)
{
    m_freshnessTimer->stop();
    QWidget::hideEvent(event);
}

void TemperaturePopup::refreshValues()
{
    const TemperatureText cpu = formatTemperature(m_cpuTemperature, m_snapshotTimestampMs);
    m_cpuValue->setText(cpu.value);
    updateStatusLabel(m_cpuStatus, cpu.status, cpu.detail, cpu.isStale);
    m_cpuValue->setToolTip(cpu.detail);

    const TemperatureText gpu = formatTemperature(m_gpuTemperature, m_snapshotTimestampMs);
    m_gpuValue->setText(gpu.value);
    updateStatusLabel(m_gpuStatus, gpu.status, gpu.detail, gpu.isStale);
    m_gpuValue->setToolTip(gpu.detail);
}

} // namespace pulse::ui
