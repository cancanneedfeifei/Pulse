#include <QtTest>

#include <QSettings>

#include "core/startup/StartupCommand.h"
#include "platform/win/AutoStart.h"

namespace {

const QString kRunKey = QStringLiteral("Software\\Pulse\\AutoStartTest");
const QString kSettingsPath = QStringLiteral("HKEY_CURRENT_USER\\Software\\Pulse\\AutoStartTest");
const QString kValueName = QStringLiteral("Pulse");

} // namespace

class TestAutoStart : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void enablesAndDisables();
    void rejectsEntryForAnotherExecutable();
    void disablingWhenAbsentIsNoOp();
};

void TestAutoStart::init()
{
    QSettings settings(kSettingsPath, QSettings::NativeFormat);
    settings.clear();
}

void TestAutoStart::cleanup()
{
    QSettings settings(kSettingsPath, QSettings::NativeFormat);
    settings.clear();
}

void TestAutoStart::enablesAndDisables()
{
    pulse::platform::AutoStart autoStart(kRunKey);
    QVERIFY(!autoStart.isEnabled());

    QString error = QStringLiteral("stale");
    QVERIFY2(autoStart.setEnabled(true, &error), qPrintable(error));
    QVERIFY(error.isEmpty());
    QVERIFY(autoStart.isEnabled());

    {
        QSettings settings(kSettingsPath, QSettings::NativeFormat);
        const QString command = settings.value(kValueName).toString();
        QVERIFY2(command.contains(QStringLiteral("--autostart")), qPrintable(command));
        QVERIFY(pulse::core::startupCommandLaunches(
            command, QCoreApplication::applicationFilePath()));
    }

    QVERIFY2(autoStart.setEnabled(false, &error), qPrintable(error));
    QVERIFY(!autoStart.isEnabled());
}

void TestAutoStart::rejectsEntryForAnotherExecutable()
{
    QSettings settings(kSettingsPath, QSettings::NativeFormat);
    settings.setValue(kValueName, QStringLiteral("\"C:\\Other\\Pulse.exe\" --autostart"));
    settings.sync();

    pulse::platform::AutoStart autoStart(kRunKey);
    QVERIFY(!autoStart.isEnabled());

    QString error;
    QVERIFY2(autoStart.setEnabled(true, &error), qPrintable(error));
    QVERIFY(autoStart.isEnabled());
}

void TestAutoStart::disablingWhenAbsentIsNoOp()
{
    pulse::platform::AutoStart autoStart(kRunKey);
    QString error;
    QVERIFY2(autoStart.setEnabled(false, &error), qPrintable(error));
    QVERIFY(error.isEmpty());
    QVERIFY(!autoStart.isEnabled());
}

QTEST_MAIN(TestAutoStart)
#include "tst_autostart.moc"
