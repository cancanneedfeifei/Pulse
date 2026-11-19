#include <QtTest>

#include <QComboBox>
#include <QListWidget>
#include <QStackedWidget>
#include <QPushButton>

#include "core/settings/AppSettings.h"
#include "ui/pages/SettingsPage.h"

class TestSettings : public QObject
{
    Q_OBJECT

private slots:
    void defaultsMatchSpec();
    void applySettingsUpdatesValues();
    void changingIntervalEmitsSettings();
    void resetRestoresDefaults();
    void sectionSwitchUpdatesContent();
    void settingsRoundTripThroughStorage();
};

void TestSettings::defaultsMatchSpec()
{
    const pulse::core::AppSettings defaults;
    QCOMPARE(defaults.samplingIntervalMs, 1000);
    QCOMPARE(defaults.chartRangeSeconds, 60);
    QVERIFY(defaults.taskbarMonitor);
    QVERIFY(defaults.closeToTray);
    QVERIFY(defaults.temperatureAlertEnabled);
    QCOMPARE(defaults.temperatureThresholdC, 85.0);
}

void TestSettings::applySettingsUpdatesValues()
{
    pulse::ui::SettingsPage page;

    pulse::core::AppSettings settings;
    settings.samplingIntervalMs = 500;
    settings.chartRangeSeconds = 300;
    settings.showGpu = false;
    settings.temperatureThresholdC = 70.0;
    page.applySettings(settings);

    QCOMPARE(page.settings().samplingIntervalMs, 500);
    QCOMPARE(page.settings().chartRangeSeconds, 300);
    QCOMPARE(page.settings().showGpu, false);
    QCOMPARE(page.settings().temperatureThresholdC, 70.0);
}

void TestSettings::changingIntervalEmitsSettings()
{
    pulse::ui::SettingsPage page;
    QSignalSpy spy(&page, &pulse::ui::SettingsPage::settingsChanged);

    pulse::core::AppSettings settings;
    settings.samplingIntervalMs = 2000;
    page.applySettings(settings);
    QVERIFY2(spy.isEmpty(), "applySettings 不应触发变更信号");

    auto *combo = page.findChild<QComboBox *>(QStringLiteral("samplingInterval"));
    QVERIFY(combo != nullptr);
    combo->setCurrentIndex(combo->findData(500));
    QCOMPARE(spy.count(), 1);
    QCOMPARE(page.settings().samplingIntervalMs, 500);
}

void TestSettings::resetRestoresDefaults()
{
    pulse::ui::SettingsPage page;
    auto *reset = page.findChild<QPushButton *>(QStringLiteral("resetSettingsButton"));
    QVERIFY(reset != nullptr);

    pulse::core::AppSettings custom;
    custom.temperatureThresholdC = 60.0;
    custom.showCpu = false;
    page.applySettings(custom);
    QCOMPARE(page.settings().temperatureThresholdC, 60.0);

    reset->click();
    QCOMPARE(page.settings().temperatureThresholdC, 85.0);
    QVERIFY(page.settings().showCpu);
}


void TestSettings::sectionSwitchUpdatesContent()
{
    pulse::ui::SettingsPage page;
    auto *nav = page.findChild<QListWidget *>(QStringLiteral("settingsNav"));
    auto *content = page.findChild<QStackedWidget *>(QStringLiteral("settingsContent"));
    QVERIFY(nav != nullptr);
    QVERIFY(content != nullptr);
    QCOMPARE(nav->count(), 5);
    QCOMPARE(content->count(), 5);

    for (int row = 0; row < nav->count(); ++row) {
        nav->setCurrentRow(row);
        QCOMPARE(content->currentIndex(), row);
    }
}


void TestSettings::settingsRoundTripThroughStorage()
{
    const pulse::core::AppSettings original = pulse::core::AppSettingsStore::load();

    pulse::core::AppSettings custom;
    custom.samplingIntervalMs = 2000;
    custom.chartRangeSeconds = 300;
    custom.showGpu = false;
    custom.showVram = false;
    custom.temperatureThresholdC = 72.0;
    custom.alertCooldownSeconds = 30;
    pulse::core::AppSettingsStore::save(custom);

    const pulse::core::AppSettings restored = pulse::core::AppSettingsStore::load();
    QCOMPARE(restored.samplingIntervalMs, 2000);
    QCOMPARE(restored.chartRangeSeconds, 300);
    QCOMPARE(restored.showGpu, false);
    QCOMPARE(restored.showVram, false);
    QCOMPARE(restored.temperatureThresholdC, 72.0);
    QCOMPARE(restored.alertCooldownSeconds, 30);

    // 还原用户原有设置
    pulse::core::AppSettingsStore::save(original);
    const pulse::core::AppSettings after = pulse::core::AppSettingsStore::load();
    QCOMPARE(after.samplingIntervalMs, original.samplingIntervalMs);
}

QTEST_MAIN(TestSettings)

#include "tst_settings.moc"
