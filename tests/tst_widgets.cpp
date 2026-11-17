#include <QtTest>

#include <QPushButton>

#include <QLabel>
#include <QImage>

#include "core/model/DataStatus.h"
#include "ui/widgets/BarMeter.h"
#include "ui/widgets/KeyValueTable.h"
#include "ui/widgets/MetricTile.h"
#include "ui/widgets/RangeSelector.h"
#include "ui/widgets/PageHeader.h"
#include "ui/widgets/StatusPill.h"
#include "ui/widgets/HardwareVisual.h"

class TestWidgets : public QObject
{
    Q_OBJECT

private slots:
    void barMeterClampsToRange();
    void barMeterHandlesNa();
    void metricTileShowsValueAndNa();
    void rangeSelectorDefaultsToOneMinute();
    void rangeSelectorEmitsSelectedRange();
    void statusPillStoresTextAndState();
    void keyValueTableCountsRows();
    void pageHeaderKeepsTitle();
    void hardwareVisualKeepsItsHardwareKind();
    void hardwareVisualsPaintAtScalableSizes();
};

void TestWidgets::barMeterClampsToRange()
{
    pulse::ui::BarMeter meter;
    meter.setMax(100.0);

    meter.setValue(pulse::core::Metric<double>::available(150.0));
    QCOMPARE(meter.ratio(), 1.0);

    meter.setValue(pulse::core::Metric<double>::available(-5.0));
    QCOMPARE(meter.ratio(), 0.0);

    meter.setValue(pulse::core::Metric<double>::available(38.0));
    QVERIFY(qAbs(meter.ratio() - 0.38) < 1e-9);
}

void TestWidgets::barMeterHandlesNa()
{
    pulse::ui::BarMeter meter;
    meter.setValue(pulse::core::Metric<double>::unavailable());
    QVERIFY(meter.isNa());
    QCOMPARE(meter.ratio(), 0.0);
}

void TestWidgets::metricTileShowsValueAndNa()
{
    pulse::ui::MetricTile tile(QStringLiteral("TEMP"));

    tile.setValue(pulse::core::Metric<double>::unavailable(), QStringLiteral("°C"), 0);
    QCOMPARE(tile.displayedValue(), QStringLiteral("N/A"));

    tile.setValue(pulse::core::Metric<double>::available(62.0), QStringLiteral("°C"), 0);
    QCOMPARE(tile.displayedValue(), QStringLiteral("62 °C"));
}

void TestWidgets::statusPillStoresTextAndState()
{
    pulse::ui::StatusPill pill;
    pill.setState(pulse::ui::StatusPill::State::Active, QStringLiteral("Connected"));
    QCOMPARE(pill.text(), QStringLiteral("Connected"));
    QCOMPARE(pill.state(), pulse::ui::StatusPill::State::Active);
}

void TestWidgets::keyValueTableCountsRows()
{
    pulse::ui::KeyValueTable table;
    QCOMPARE(table.rowCount(), 0);

    table.addRow(QStringLiteral("Model"), QStringLiteral("i7-12700H"));
    table.addRow(QStringLiteral("Cores"), QStringLiteral("12"));
    QCOMPARE(table.rowCount(), 2);

    table.clear();
    QCOMPARE(table.rowCount(), 0);
}

void TestWidgets::pageHeaderKeepsTitle()
{
    pulse::ui::PageHeader header(QStringLiteral("CPU"));
    QCOMPARE(header.title(), QStringLiteral("CPU"));
}

void TestWidgets::hardwareVisualKeepsItsHardwareKind()
{
    const pulse::ui::HardwareVisual visual(pulse::ui::HardwareKind::GraphicsCard);
    QCOMPARE(visual.hardwareKind(), pulse::ui::HardwareKind::GraphicsCard);
}

void TestWidgets::hardwareVisualsPaintAtScalableSizes()
{
    const pulse::ui::HardwareKind kinds[] = {
        pulse::ui::HardwareKind::Processor,
        pulse::ui::HardwareKind::GraphicsCard,
        pulse::ui::HardwareKind::Memory,
        pulse::ui::HardwareKind::Storage,
        pulse::ui::HardwareKind::Network,
        pulse::ui::HardwareKind::Power,
    };

    for (const auto kind : kinds) {
        pulse::ui::HardwareVisual visual(kind);
        visual.resize(230, 120);
        visual.setActivity(pulse::core::Metric<double>::available(68.0));
        QImage image(230, 120, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        visual.render(&image);

        int paintedPixels = 0;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                paintedPixels += qAlpha(image.pixel(x, y)) > 0 ? 1 : 0;
            }
        }
        QVERIFY(paintedPixels > 100);
    }
}


void TestWidgets::rangeSelectorDefaultsToOneMinute()
{
    pulse::ui::RangeSelector selector;
    QCOMPARE(selector.rangeSeconds(), 60);

    const auto buttons = selector.findChildren<QPushButton *>(QStringLiteral("rangeButton"));
    QCOMPARE(buttons.size(), 3);
    int checked = 0;
    for (auto *button : buttons) {
        if (button->isChecked()) {
            ++checked;
        }
    }
    QCOMPARE(checked, 1);
}

void TestWidgets::rangeSelectorEmitsSelectedRange()
{
    pulse::ui::RangeSelector selector;
    QSignalSpy spy(&selector, &pulse::ui::RangeSelector::rangeChanged);

    const auto buttons = selector.findChildren<QPushButton *>(QStringLiteral("rangeButton"));
    QCOMPARE(buttons.size(), 3);
    buttons.last()->click();

    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.first().at(0).toInt(), 300);
    QCOMPARE(selector.rangeSeconds(), 300);
}

QTEST_MAIN(TestWidgets)
#include "tst_widgets.moc"
