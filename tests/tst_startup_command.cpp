#include <QtTest>

#include "core/startup/StartupCommand.h"

class TestStartupCommand : public QObject
{
    Q_OBJECT

private slots:
    void quotesPathAndAppendsArguments();
    void normalizesSeparators();
    void matchesQuotedCommandWithArguments();
    void matchesCaseInsensitivelyAndUnquotedPath();
    void rejectsOtherExecutable();
    void rejectsEmptyOrUnclosed();
};

void TestStartupCommand::quotesPathAndAppendsArguments()
{
    const QString command = pulse::core::makeStartupCommand(
        QStringLiteral("C:\\Program Files\\Pulse\\Pulse.exe"), QStringLiteral("--autostart"));
    QCOMPARE(command, QStringLiteral("\"C:\\Program Files\\Pulse\\Pulse.exe\" --autostart"));

    QCOMPARE(pulse::core::makeStartupCommand(QStringLiteral("C:\\Pulse\\Pulse.exe")),
             QStringLiteral("\"C:\\Pulse\\Pulse.exe\""));
}

void TestStartupCommand::normalizesSeparators()
{
    QCOMPARE(pulse::core::makeStartupCommand(QStringLiteral("D:/Apps/Pulse.exe")),
             QStringLiteral("\"D:\\Apps\\Pulse.exe\""));
    QCOMPARE(pulse::core::makeStartupCommand(QStringLiteral("D:/Agent项目开发/Pulse/Pulse.exe")),
             QStringLiteral("\"D:\\Agent项目开发\\Pulse\\Pulse.exe\""));
}

void TestStartupCommand::matchesQuotedCommandWithArguments()
{
    const QString exe = QStringLiteral("C:\\Program Files\\Pulse\\Pulse.exe");
    QVERIFY(pulse::core::startupCommandLaunches(
        QStringLiteral("\"C:\\Program Files\\Pulse\\Pulse.exe\" --autostart"), exe));
}

void TestStartupCommand::matchesCaseInsensitivelyAndUnquotedPath()
{
    const QString exe = QStringLiteral("C:\\Program Files\\Pulse\\Pulse.exe");
    QVERIFY(pulse::core::startupCommandLaunches(
        QStringLiteral("\"c:/program files/PULSE/PULSE.EXE\" --autostart"), exe));
    QVERIFY(pulse::core::startupCommandLaunches(
        QStringLiteral("C:\\Tools\\Pulse.exe --autostart"), QStringLiteral("C:\\Tools\\Pulse.exe")));
}

void TestStartupCommand::rejectsOtherExecutable()
{
    const QString exe = QStringLiteral("C:\\Program Files\\Pulse\\Pulse.exe");
    QVERIFY(!pulse::core::startupCommandLaunches(
        QStringLiteral("\"C:\\Other\\Pulse.exe\" --autostart"), exe));
    QVERIFY(!pulse::core::startupCommandLaunches(
        QStringLiteral("\"C:\\Program Files\\Pulse\\Pulse.exe.bak\""), exe));
}

void TestStartupCommand::rejectsEmptyOrUnclosed()
{
    const QString exe = QStringLiteral("C:\\Pulse\\Pulse.exe");
    QVERIFY(!pulse::core::startupCommandLaunches(QString(), exe));
    QVERIFY(!pulse::core::startupCommandLaunches(QStringLiteral("  "), exe));
    QVERIFY(!pulse::core::startupCommandLaunches(
        QStringLiteral("\"C:\\Pulse\\Pulse.exe"), exe));
    QVERIFY(!pulse::core::startupCommandLaunches(QStringLiteral("\"C:\\Pulse\\Pulse.exe\""),
                                                 QString()));
}

QTEST_MAIN(TestStartupCommand)
#include "tst_startup_command.moc"
