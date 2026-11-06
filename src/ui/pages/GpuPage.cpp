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

GpuPage::GpuPage(QWidget *parent)
    : Page(parent)
{
    setObjectName(QStringLiteral("gpuPage"));

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(16);

    auto *header = new PageHeader(QStringLiteral("GPU"), this);
    outer->addWidget(header);

    // 使用率 = PDH GPU Engine 聚合口径，不是厂商原生利用率
    m_a = new MetricTile(QStringLiteral("USAGE (PDH AGGREGATE)"), this);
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

    const core::GpuInfo *primary = &snapshot.gpus.front();
    for (const auto &candidate : snapshot.gpus) {
        if (candidate.isPrimary) {
            primary = &candidate;
            break;
        }
    }
    const auto &gpu = *primary;
    m_a->setValue(gpu.usagePercent, QStringLiteral("%"), 0);
    m_b->setValue(gpu.temperatureC, QStringLiteral("°C"), 0);
    if (gpu.vramUsedBytes.value.has_value()) {
        m_c->setValue(core::Metric<double>::available(static_cast<double>(*gpu.vramUsedBytes.value) / (1024.0 * 1024.0 * 1024.0)), QStringLiteral("GB"), 1);
    } else {
        m_c->setValue(core::Metric<double>::unavailable(), QString(), 0);
    }
    m_d->setValue(gpu.powerW, QStringLiteral("W"), 1);

    m_table->clear();
    for (const auto &gpu : snapshot.gpus) {
        const QString usage = gpu.usagePercent.value.has_value()
                                  ? QStringLiteral("%1 % (PDH aggregate)")
                                        .arg(QString::number(*gpu.usagePercent.value, 'f', 0))
                                  : QStringLiteral("usage N/A");
        const QString vram =
            (gpu.vramUsedBytes.value.has_value() && gpu.vramTotalBytes.value.has_value())
                ? QStringLiteral("%1 / %2 GB")
                      .arg(QString::number(static_cast<double>(*gpu.vramUsedBytes.value) / (1024.0 * 1024.0 * 1024.0), 'f', 1),
                           QString::number(static_cast<double>(*gpu.vramTotalBytes.value) / (1024.0 * 1024.0 * 1024.0), 'f', 1))
                : QStringLiteral("VRAM N/A");
        const QString temp = gpu.temperatureC.value.has_value()
                                 ? QStringLiteral("%1 °C").arg(QString::number(*gpu.temperatureC.value, 'f', 0))
                                 : QStringLiteral("temp N/A");
        m_table->addRow(gpu.name, QStringLiteral("%1 · VRAM %2 · %3 · %4")
                                     .arg(usage, vram, temp, gpu.vendor));
    }
}

} // namespace pulse::ui
