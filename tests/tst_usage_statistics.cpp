#include <QtTest>

#include "core/analysis/UsageStatistics.h"

namespace {

pulse::core::HistorySeries makeSeries(std::initializer_list<std::optional<double>> values,
                                      qint64 stepMs = 1000)
{
    pulse::core::HistorySeries series;
    qint64 stamp = 0;
    for (const auto &value : values) {
        series.timestampsMs.push_back(stamp);
        series.values.push_back(value);
        stamp += stepMs;
    }
    return series;
}

} // namespace

class TestUsageStatistics : public QObject
{
    Q_OBJECT

private slots:
    void reportsChangeAgainstWindowMean();
    void requiresEnoughSamples();
    void rejectsZeroMean();
    void skipsEmptySamplesInMean();
    void ignoresSamplesOutsideWindow();
};

void TestUsageStatistics::reportsChangeAgainstWindowMean()
{
    // 均值 (10+10+10+10+20)/5 = 12，当前 20 → +66.7%
    const auto series = makeSeries({10.0, 10.0, 10.0, 10.0, 20.0});
    const auto change = pulse::core::percentChangeFromMean(series, 4000, 60000);
    QVERIFY(change.has_value());
    QVERIFY(qAbs(*change - 66.6667) < 0.01);
}

void TestUsageStatistics::requiresEnoughSamples()
{
    const auto series = makeSeries({10.0, 20.0});
    QVERIFY(!pulse::core::percentChangeFromMean(series, 1000, 60000).has_value());
}

void TestUsageStatistics::rejectsZeroMean()
{
    const auto series = makeSeries({0.0, 0.0, 0.0, 0.0, 0.0, 0.0});
    QVERIFY(!pulse::core::percentChangeFromMean(series, 5000, 60000).has_value());
}

void TestUsageStatistics::skipsEmptySamplesInMean()
{
    // 空样本不参与均值：有效值 10,10,10,10,15 均值 11，当前 15 → +36.4%
    const auto series = makeSeries({10.0, std::nullopt, 10.0, std::nullopt, 10.0, 10.0, 15.0});
    const auto change = pulse::core::percentChangeFromMean(series, 6000, 60000);
    QVERIFY(change.has_value());
    QVERIFY(qAbs(*change - 36.3636) < 0.01);
}

void TestUsageStatistics::ignoresSamplesOutsideWindow()
{
    // 10 秒前的 1000% 不属于 5 秒窗口，不应该被算进去；
    // 窗口内 10,10,10,10,20 均值 12 → +66.7%
    pulse::core::HistorySeries series;
    series.timestampsMs = {0, 6000, 7000, 8000, 9000, 10000};
    series.values = {1000.0, 10.0, 10.0, 10.0, 10.0, 20.0};
    const auto change = pulse::core::percentChangeFromMean(series, 10000, 5000);
    QVERIFY(change.has_value());
    QVERIFY(qAbs(*change - 66.6667) < 0.01);
}

QTEST_MAIN(TestUsageStatistics)
#include "tst_usage_statistics.moc"
