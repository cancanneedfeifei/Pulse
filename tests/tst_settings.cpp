#include <QtTest>

#include "ui/pages/SettingsPage.h"

class TestSettings : public QObject
{
    Q_OBJECT

private slots:
    void defaultIntervalIsOneSecond();
    void intervalCanBeChanged();
    void invalidIntervalIsIgnored();
};

void TestSettings::defaultIntervalIsOneSecond()
{
    pulse::ui::SettingsPage page;
    QCOMPARE(page.samplingIntervalMs(), 1000);
}

void TestSettings::intervalCanBeChanged()
{
    pulse::ui::SettingsPage page;
    page.setSamplingIntervalMs(2000);
    QCOMPARE(page.samplingIntervalMs(), 2000);
}

void TestSettings::invalidIntervalIsIgnored()
{
    pulse::ui::SettingsPage page;
    page.setSamplingIntervalMs(999);
    QCOMPARE(page.samplingIntervalMs(), 1000);
}

QTEST_MAIN(TestSettings)
#include "tst_settings.moc"
