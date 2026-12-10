#include <QtTest>

#include <optional>
#include <vector>

#include "ui/widgets/LineChart.h"

namespace {
using Points = std::vector<std::optional<double>>;
using Segments = std::vector<std::pair<int, int>>;
} // namespace

class TestLineChart : public QObject
{
    Q_OBJECT

private slots:
    void segmentsBreaksAtGap();
    void segmentsHandlesAllEmpty();
    void segmentsHandlesAllValid();
    void axisTickCountDependsOnMode();
    void indexAtXMapsEdgesAndClamps();
    void indexAtXRejectsTinySeries();
    void hoverValueFormatting();
};

void TestLineChart::segmentsBreaksAtGap()
{
    const Points points{1.0, 2.0, std::nullopt, 4.0, 5.0, 6.0};
    const Segments expected{{0, 1}, {3, 5}};
    QCOMPARE(pulse::ui::LineChart::segments(points), expected);
}

void TestLineChart::segmentsHandlesAllEmpty()
{
    const Points points{std::nullopt, std::nullopt};
    QVERIFY(pulse::ui::LineChart::segments(points).empty());
}

void TestLineChart::segmentsHandlesAllValid()
{
    const Points points{1.0, 2.0, 3.0};
    const Segments expected{{0, 2}};
    QCOMPARE(pulse::ui::LineChart::segments(points), expected);
}

void TestLineChart::axisTickCountDependsOnMode()
{
    pulse::ui::LineChart chart;
    chart.setMode(pulse::ui::ChartMode::Axis);
    QCOMPARE(chart.axisTickCount(), 4);
    chart.setMode(pulse::ui::ChartMode::Spark);
    QCOMPARE(chart.axisTickCount(), 0);
}

void TestLineChart::indexAtXMapsEdgesAndClamps()
{
    using pulse::ui::LineChart;
    QCOMPARE(LineChart::indexAtX(0.0, 10.0, 100.0, 5), 0);
    QCOMPARE(LineChart::indexAtX(10.0, 10.0, 100.0, 5), 0);
    QCOMPARE(LineChart::indexAtX(60.0, 10.0, 100.0, 5), 2);
    QCOMPARE(LineChart::indexAtX(110.0, 10.0, 100.0, 5), 4);
    // 超出绘图区两侧要夹紧，不能回绕到另一端
    QCOMPARE(LineChart::indexAtX(-40.0, 10.0, 100.0, 5), 0);
    QCOMPARE(LineChart::indexAtX(400.0, 10.0, 100.0, 5), 4);
}

void TestLineChart::indexAtXRejectsTinySeries()
{
    using pulse::ui::LineChart;
    QCOMPARE(LineChart::indexAtX(50.0, 10.0, 100.0, 1), -1);
    QCOMPARE(LineChart::indexAtX(50.0, 10.0, 100.0, 0), -1);
    QCOMPARE(LineChart::indexAtX(50.0, 10.0, 0.0, 5), -1);
}

void TestLineChart::hoverValueFormatting()
{
    using pulse::ui::LineChart;
    QCOMPARE(LineChart::formatHoverValue(3.14159), QStringLiteral("3.14"));
    QCOMPARE(LineChart::formatHoverValue(12.345), QStringLiteral("12.3"));
    QCOMPARE(LineChart::formatHoverValue(128.6), QStringLiteral("129"));
    QCOMPARE(LineChart::formatHoverValue(0.0), QStringLiteral("0.00"));
}

QTEST_MAIN(TestLineChart)
#include "tst_linechart.moc"
