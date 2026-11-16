#include <QtTest>

#include "ui/theme/Theme.h"

class TestTheme : public QObject
{
    Q_OBJECT

private slots:
    void colorsMatchDesignTokens();
    void metricsMatchDesignTokens();
    void styleSheetHasTokensSubstituted();
};

void TestTheme::colorsMatchDesignTokens()
{
    const auto &c = pulse::ui::theme::colors();
    QCOMPARE(c.background.name(), QStringLiteral("#0b0f14"));
    QCOMPARE(c.surface.name(), QStringLiteral("#151c25"));
    QCOMPARE(c.secondarySurface.name(), QStringLiteral("#1c2632"));
    QCOMPARE(c.primary.name(), QStringLiteral("#a3ff5f"));
    QCOMPARE(c.text.name(), QStringLiteral("#e8edf2"));
    QCOMPARE(c.secondaryText.name(), QStringLiteral("#8b98a8"));
    QCOMPARE(c.border.name(), QStringLiteral("#28323e"));
    QCOMPARE(c.warning.name(), QStringLiteral("#ffb454"));
    QCOMPARE(c.danger.name(), QStringLiteral("#ff6573"));
    QCOMPARE(c.cyan.name(), QStringLiteral("#5fd9e8"));
    QCOMPARE(c.blue.name(), QStringLiteral("#78a5ff"));
    QCOMPARE(c.purple.name(), QStringLiteral("#b08cff"));
}

void TestTheme::metricsMatchDesignTokens()
{
    const auto &m = pulse::ui::theme::metrics();
    QCOMPARE(m.gap, 16);
    QCOMPARE(m.pagePadding, 24);
    QCOMPARE(m.cardPadding, 16);
    QCOMPARE(m.radiusCard, 6);
    QCOMPARE(m.radiusChip, 4);
    QCOMPARE(m.radiusBar, 2);
}

void TestTheme::styleSheetHasTokensSubstituted()
{
    const QString css = pulse::ui::theme::loadStyleSheet();
    QVERIFY(!css.isEmpty());
    QVERIFY(!css.contains(QStringLiteral("@background")));
    QVERIFY(css.contains(QStringLiteral("#0b0f14")));
    QVERIFY(css.contains(QStringLiteral("#b08cff")));
}

QTEST_MAIN(TestTheme)
#include "tst_theme.moc"
