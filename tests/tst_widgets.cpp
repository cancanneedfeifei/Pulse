#include <QtTest>

#include "core/model/SystemSnapshot.h"

#include <QPushButton>

#include <QLabel>
#include <QImage>

#include "core/model/DataStatus.h"
#include "ui/widgets/BarMeter.h"
#include "ui/widgets/KeyValueTable.h"
#include "ui/widgets/MetricTile.h"
#include "ui/widgets/RangeSelector.h"
#include <QGuiApplication>
#include <QScreen>

#include "ui/widgets/TaskbarMonitor.h"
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
    void taskbarMonitorBuildsTwoLines();
    void taskbarMonitorHandlesMissingData();
    void taskbarMonitorStaysHiddenWhenInactive();
    void taskbarMonitorFallsBackToBottomBand();
    void statusPillStoresTextAndState();
    void keyValueTableCountsRows();
    void keyValueTableUpdatesRowsInPlace();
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

void TestWidgets::keyValueTableUpdatesRowsInPlace()
{
    pulse::ui::KeyValueTable table;
    table.setRows({{QStringLiteral("A"), QStringLiteral("1")}, {QStringLiteral("B"), QStringLiteral("2")}});
    QCOMPARE(table.rowCount(), 2);

    auto *firstKey = table.findChildren<QLabel *>(QStringLiteral("kvKey")).at(0);
    QList<QLabel *> before = table.findChildren<QLabel *>(QStringLiteral("kvValue"));

    // 行数不变：必须复用同一批控件（重建会让外层滚动区把滚动条夹回上方）
    table.setRows({{QStringLiteral("A"), QStringLiteral("10")}, {QStringLiteral("B"), QStringLiteral("20")}});
    QList<QLabel *> after = table.findChildren<QLabel *>(QStringLiteral("kvValue"));
    QCOMPARE(after.size(), 2);
    QCOMPARE(after.at(0), before.at(0));
    QCOMPARE(after.at(1), before.at(1));
    QCOMPARE(table.findChildren<QLabel *>(QStringLiteral("kvKey")).at(0), firstKey);
    QCOMPARE(after.at(1)->text(), QStringLiteral("20"));

    // 行数变少：多余行必须真正移除
    table.setRows({{QStringLiteral("A"), QStringLiteral("100")}});
    QCOMPARE(table.rowCount(), 1);
    QCOMPARE(table.findChildren<QLabel *>(QStringLiteral("kvKey")).size(), 1);
    QCOMPARE(table.findChildren<QLabel *>(QStringLiteral("kvValue")).size(), 1);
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


void TestWidgets::taskbarMonitorBuildsTwoLines()
{
    pulse::core::SystemSnapshot snapshot;
    snapshot.cpu.usagePercent = pulse::core::Metric<double>::available(42.5);
    snapshot.cpu.temperatureC = pulse::core::Metric<double>::available(70.0);
    snapshot.memory.totalBytes = 16ull * 1024 * 1024 * 1024;
    snapshot.memory.usedBytes = pulse::core::Metric<quint64>::available(9ull * 1024 * 1024 * 1024);

    pulse::core::GpuInfo gpu;
    gpu.name = QStringLiteral("NVIDIA GeForce RTX 3050");
    gpu.vendorId = 0x10DE;
    gpu.usagePercent = pulse::core::Metric<double>::available(25.7);
    gpu.temperatureC = pulse::core::Metric<double>::available(58.0);
    gpu.vramUsedBytes = pulse::core::Metric<quint64>::available(1ull * 1024 * 1024 * 1024);
    gpu.vramTotalBytes = pulse::core::Metric<quint64>::available(4ull * 1024 * 1024 * 1024);
    snapshot.gpus.push_back(gpu);

    pulse::core::NetworkInfo nic;
    nic.rxBytesPerSec = pulse::core::Metric<double>::available(12.8 * 1024);
    nic.txBytesPerSec = pulse::core::Metric<double>::available(1.4 * 1024);
    snapshot.network.push_back(nic);

    const auto lines = pulse::ui::TaskbarMonitor::buildLines(snapshot);
    QCOMPARE(lines.size(), 2);

    QString first;
    for (const auto &segment : lines.at(0)) {
        first += segment.text;
    }
    QString second;
    for (const auto &segment : lines.at(1)) {
        second += segment.text;
    }

    QVERIFY2(first.contains(QStringLiteral("42.5%")), qPrintable(first));
    QVERIFY2(first.contains(QStringLiteral("70°C")), qPrintable(first));
    QVERIFY2(first.contains(QStringLiteral("25.7%")), qPrintable(first));
    QVERIFY2(!first.contains(QStringLiteral("K")), "任务栏条不应再显示网络速率");
    QVERIFY2(second.contains(QStringLiteral("9.0G/16.0G")), qPrintable(second));
    QVERIFY2(second.contains(QStringLiteral("1.0G/4.0G")), qPrintable(second));
}

void TestWidgets::taskbarMonitorHandlesMissingData()
{
    const pulse::core::SystemSnapshot empty;
    const auto lines = pulse::ui::TaskbarMonitor::buildLines(empty);
    QCOMPARE(lines.size(), 2);

    QString text;
    for (const auto &line : lines) {
        for (const auto &segment : line) {
            text += segment.text;
        }
    }
    QVERIFY2(text.contains(QStringLiteral("N/A")), qPrintable(text));
    QVERIFY2(!text.contains(QStringLiteral("0.0%")), "缺失数据不得显示为 0");
}


void TestWidgets::taskbarMonitorStaysHiddenWhenInactive()
{
    pulse::ui::TaskbarMonitor monitor;

    monitor.show();
    monitor.setActive(false);
    QVERIFY2(!monitor.isActive(), "关闭后必须记录为未激活");
    QVERIFY2(!monitor.isVisible(), "关闭后不得保持可见");

    // 关闭期间即使有新快照，也不得自动显示
    monitor.setSnapshot(pulse::core::SystemSnapshot());
    QVERIFY2(!monitor.isVisible(), "关闭期间收到快照不得重新显示");

    monitor.setActive(true);
    QVERIFY(monitor.isActive());
}


void TestWidgets::taskbarMonitorFallsBackToBottomBand()
{
    pulse::ui::TaskbarMonitor monitor;
    monitor.setActive(true);

    QScreen *screen = QGuiApplication::primaryScreen();
    QVERIFY(screen != nullptr);
    const QRect geo = screen->geometry();

    // 无任务栏（全屏应用/自动隐藏）时回退为屏幕底部条带，而不是直接隐藏
    QVERIFY2(monitor.isVisible(), "任务栏不可见时应回退到底部条带而非隐藏");
    QVERIFY(monitor.geometry().bottom() <= geo.bottom());
    QVERIFY(monitor.geometry().height() >= 24);
    QVERIFY(monitor.geometry().width() > 0);
}

QTEST_MAIN(TestWidgets)
#include "tst_widgets.moc"
