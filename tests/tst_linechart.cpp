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

QTEST_MAIN(TestLineChart)
#include "tst_linechart.moc"
