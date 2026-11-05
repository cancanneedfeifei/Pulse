#include "ui/pages/GpuPage.h"

#include <QHBoxLayout>
#include <QVBoxLayout>

#include "core/model/SystemSnapshot.h"
#include "ui/widgets/KeyValueTable.h"
#include "ui/widgets/LineChart.h"
#include "ui/widgets/MetricTile.h"
#include "ui/widgets/PageHeader.h"
#include "ui/widgets/SectionPanel.h"

namespace pulse::ui {
namespace {
QString gb(quint64 bytes)
{
    return QStringLiteral("%1 GB").arg(QString::number(static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0), 'f', 1));
}
} // namespace

GpuPage::GpuPage(QWidget *parent)
    : Page(parent)
{
    setObjectName(QStringLiteral("gpuPage"));

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(16);

    auto *header = new PageHeader(QStringLiteral("GPU"), this);
    outer->addWidget(header);

    m_a = new MetricTile(QStringLiteral("USAGE"), this);
    m_b = new MetricTile(QStringLiteral("TEMPERATURE"), this);
    m_c = new MetricTile(QStringLiteral("VRAM USED"), this);
    m_d = new MetricTile(QStringLiteral("POWER"), this);
    auto *row = new QHBoxLayout();
    row->setSpacing(32);
    row->addWidget(m_a);
    row->addWidget(m_b);
    row->addWidget(m_c);
    row->addWidget(m_d);
    row->addStretch(1);
    outer->addLayout(row);

    m_chart = new LineChart(this);
    m_chart->setMode(ChartMode::Axis);
    m_chart->setRange(0.0, 100.0);
    m_chart->setMinimumHeight(180);
    outer->addWidget(m_chart);

    auto *panel = new SectionPanel(QStringLiteral("DETAILS"), this);
    m_table = new KeyValueTable(this);
    panel->setContent(m_table);
    outer->addWidget(panel);
    outer->addStretch(1);
}

void GpuPage::setSnapshot(const core::SystemSnapshot &snapshot)
{
    if (snapshot.gpus.empty()) {
        m_a->setValue(core::Metric<double>::unavailable(), QString(), 0);
        m_b->setValue(core::Metric<double>::unavailable(), QString(), 0);
        m_c->setValue(core::Metric<double>::unavailable(), QString(), 0);
        m_d->setValue(core::Metric<double>::unavailable(), QString(), 0);
        m_chart->setSeries({});
        return;
    }

    const auto &gpu = snapshot.gpus.front();
    m_a->setValue(gpu.usagePercent, QStringLiteral("%"), 0);
    m_b->setValue(gpu.temperatureC, QStringLiteral("°C"), 0);
    if (gpu.vramUsedBytes.value.has_value()) {
        m_c->setValue(core::Metric<double>::available(static_cast<double>(*gpu.vramUsedBytes.value) / (1024.0 * 1024.0 * 1024.0)), QStringLiteral("GB"), 1);
    } else {
        m_c->setValue(core::Metric<double>::unavailable(), QString(), 0);
    }
    m_d->setValue(gpu.powerW, QStringLiteral("W"), 1);

    m_table->clear();
    m_table->addRow(QStringLiteral("Model"), gpu.name.isEmpty() ? QStringLiteral("N/A") : gpu.name);
    m_table->addRow(QStringLiteral("VRAM"),
                    gpu.vramTotalBytes.value.has_value() ? gb(*gpu.vramTotalBytes.value) : QStringLiteral("N/A"));
    m_table->addRow(QStringLiteral("Core clock"), gpu.coreClockMHz.value.has_value()
                        ? QStringLiteral("%1 MHz").arg(QString::number(*gpu.coreClockMHz.value, 'f', 0))
                        : QStringLiteral("N/A"));
    m_table->addRow(QStringLiteral("Fan"), gpu.fanPercent.value.has_value()
                        ? QStringLiteral("%1 %").arg(QString::number(*gpu.fanPercent.value, 'f', 0))
                        : QStringLiteral("N/A"));
}

} // namespace pulse::ui
