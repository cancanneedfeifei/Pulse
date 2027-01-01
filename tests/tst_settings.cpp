#include <QtTest>

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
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
    void systemAlertTogglesAreExposed();
    void systemAlertSettingsRoundTrip();
    void autoStartCheckEmitsRequest();
    void setAutoStartEnabledDoesNotEmit();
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

void TestSettings::systemAlertTogglesAreExposed()
{
    pulse::ui::SettingsPage page;
    pulse::core::AppSettings settings;
    settings.networkAlertEnabled = false;
    settings.wifiBandAlertEnabled = false;
    settings.diskAlertEnabled = false;
    settings.diskAlertThresholdPercent = 15.0;
    settings.cpuAlertEnabled = false;
    page.applySettings(settings);

    auto *network = page.findChild<QCheckBox *>(QStringLiteral("networkAlertCheck"));
    auto *wifiBand = page.findChild<QCheckBox *>(QStringLiteral("wifiBandAlertCheck"));
    auto *disk = page.findChild<QCheckBox *>(QStringLiteral("diskAlertCheck"));
    auto *diskPercent = page.findChild<QDoubleSpinBox *>(QStringLiteral("diskAlertThreshold"));
    auto *cpu = page.findChild<QCheckBox *>(QStringLiteral("cpuAlertCheck"));
    QVERIFY2(network != nullptr, "设置页应能单独关闭网络提醒");
    QVERIFY2(wifiBand != nullptr, "设置页应能单独关闭 Wi-Fi 频段提醒");
    QVERIFY2(disk != nullptr, "设置页应能单独关闭磁盘提醒");
    QVERIFY2(diskPercent != nullptr, "设置页应能调整磁盘剩余阈值");
    QVERIFY2(cpu != nullptr, "设置页应能单独关闭 CPU 持续负载提醒");

    QVERIFY(!network->isChecked());
    QVERIFY(!wifiBand->isChecked());
    QVERIFY(!disk->isChecked());
    QCOMPARE(diskPercent->value(), 15.0);
    QVERIFY(!cpu->isChecked());
    QVERIFY(!page.settings().networkAlertEnabled);
    QVERIFY(!page.settings().wifiBandAlertEnabled);
    QVERIFY(!page.settings().diskAlertEnabled);
    QVERIFY(!page.settings().cpuAlertEnabled);
}

void TestSettings::systemAlertSettingsRoundTrip()
{
    const pulse::core::AppSettings original = pulse::core::AppSettingsStore::load();

    pulse::core::AppSettings custom = original;
    custom.networkAlertEnabled = false;
    custom.wifiBandAlertEnabled = false;
    custom.diskAlertEnabled = false;
    custom.diskAlertThresholdPercent = 20.0;
    custom.cpuAlertEnabled = false;
    pulse::core::AppSettingsStore::save(custom);

    const pulse::core::AppSettings restored = pulse::core::AppSettingsStore::load();
    QCOMPARE(restored.networkAlertEnabled, false);
    QCOMPARE(restored.wifiBandAlertEnabled, false);
    QCOMPARE(restored.diskAlertEnabled, false);
    QCOMPARE(restored.diskAlertThresholdPercent, 20.0);
    QCOMPARE(restored.cpuAlertEnabled, false);

    pulse::core::AppSettingsStore::save(original);
}

void TestSettings::autoStartCheckEmitsRequest()
{
    pulse::ui::SettingsPage page;
    auto *box = page.findChild<QCheckBox *>(QStringLiteral("autoStartCheck"));
    QVERIFY2(box != nullptr, "设置页应提供开机自启勾选框");
    QVERIFY(!box->isChecked());

    QSignalSpy requestSpy(&page, &pulse::ui::SettingsPage::autoStartRequested);
    QSignalSpy settingsSpy(&page, &pulse::ui::SettingsPage::settingsChanged);
    box->setChecked(true);
    QCOMPARE(requestSpy.count(), 1);
    QCOMPARE(requestSpy.at(0).at(0).toBool(), true);
    QVERIFY2(settingsSpy.isEmpty(), "开机自启由注册表持有，不应进入 AppSettings");
}

void TestSettings::setAutoStartEnabledDoesNotEmit()
{
    pulse::ui::SettingsPage page;
    auto *box = page.findChild<QCheckBox *>(QStringLiteral("autoStartCheck"));
    QVERIFY(box != nullptr);

    QSignalSpy requestSpy(&page, &pulse::ui::SettingsPage::autoStartRequested);
    page.setAutoStartEnabled(true);
    QVERIFY(box->isChecked());
    page.setAutoStartEnabled(false);
    QVERIFY(!box->isChecked());
    QCOMPARE(requestSpy.count(), 0);
}

QTEST_MAIN(TestSettings)

#include "tst_settings.moc"
