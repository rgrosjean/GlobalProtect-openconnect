// Tests for the theme module: which Catppuccin flavour the client picks from the
// desktop, and the colour of each palette role, shield and Connect button state.
// Expected colours come from Catppuccin's published palette (as listed in the
// catppuccin-theme spec), not from the module's own table.

#include <QtGui/QColor>
#include <QtGui/QPalette>
#include <QtTest/QTest>

#include <tuple>

#include "theme.h"

Q_DECLARE_METATYPE(ColourScheme)
Q_DECLARE_METATYPE(Flavour)
Q_DECLARE_METATYPE(QPalette::ColorRole)

namespace {

// Catppuccin colours used by the client, from the published palette.
struct Colours {
    QColor text, subtext0, overlay1, overlay0, surface2, surface1, surface0, base, mantle, crust,
        blue, lavender, green, yellow;
};

const Colours latte{
    QColor("#4c4f69"), QColor("#6c6f85"), QColor("#8c8fa1"), QColor("#9ca0b0"), QColor("#acb0be"),
    QColor("#bcc0cc"), QColor("#ccd0da"), QColor("#eff1f5"), QColor("#e6e9ef"), QColor("#dce0e8"),
    QColor("#1e66f5"), QColor("#7287fd"), QColor("#40a02b"), QColor("#df8e1d")
};

const Colours mocha{
    QColor("#cdd6f4"), QColor("#a6adc8"), QColor("#7f849c"), QColor("#6c7086"), QColor("#585b70"),
    QColor("#45475a"), QColor("#313244"), QColor("#1e1e2e"), QColor("#181825"), QColor("#11111b"),
    QColor("#89b4fa"), QColor("#b4befe"), QColor("#a6e3a1"), QColor("#f9e2af")
};

Theme latteTheme() { return themeFor(ColourScheme::Light, QColor("#f0f0f0")); }
Theme mochaTheme() { return themeFor(ColourScheme::Dark, QColor("#202020")); }

// One row per flavour and palette role, with the agreed Catppuccin colour.
void addRoleRows(const char *flavourName, const Theme &theme, const Colours &c)
{
    const struct {
        const char *name;
        QPalette::ColorRole role;
        QColor colour;
    } roles[] = {
        { "Window", QPalette::Window, c.base },
        { "WindowText", QPalette::WindowText, c.text },
        { "Text", QPalette::Text, c.text },
        { "ButtonText", QPalette::ButtonText, c.text },
        { "Base", QPalette::Base, c.mantle },
        { "AlternateBase", QPalette::AlternateBase, c.crust },
        { "Button", QPalette::Button, c.surface0 },
        { "Mid", QPalette::Mid, c.surface1 },
        { "Midlight", QPalette::Midlight, c.surface2 },
        { "Dark", QPalette::Dark, c.crust },
        { "PlaceholderText", QPalette::PlaceholderText, c.overlay1 },
        { "Highlight", QPalette::Highlight, c.blue },
        { "HighlightedText", QPalette::HighlightedText, c.base },
        { "Link", QPalette::Link, c.blue },
        { "LinkVisited", QPalette::LinkVisited, c.lavender },
        { "ToolTipBase", QPalette::ToolTipBase, c.surface0 },
        { "ToolTipText", QPalette::ToolTipText, c.text },
    };
    for (const auto &r : roles) {
        QTest::addRow("%s %s", flavourName, r.name) << theme.palette << r.role << r.colour;
    }
}

} // namespace

class TestTheme : public QObject
{
    Q_OBJECT

private slots:
    // The desktop's colour scheme decides, whatever the system window colour.
    void schemePicksFlavour_data()
    {
        QTest::addColumn<ColourScheme>("scheme");
        QTest::addColumn<QColor>("systemWindow");
        QTest::addColumn<Flavour>("flavour");

        QTest::newRow("Dark, dark window") << ColourScheme::Dark << QColor("#202020") << Flavour::Mocha;
        QTest::newRow("Dark, light window") << ColourScheme::Dark << QColor("#f0f0f0") << Flavour::Mocha;
        QTest::newRow("Light, dark window") << ColourScheme::Light << QColor("#202020") << Flavour::Latte;
        QTest::newRow("Light, light window") << ColourScheme::Light << QColor("#f0f0f0") << Flavour::Latte;
    }

    void schemePicksFlavour()
    {
        QFETCH(ColourScheme, scheme);
        QFETCH(QColor, systemWindow);
        QFETCH(Flavour, flavour);

        QCOMPARE(themeFor(scheme, systemWindow).flavour, flavour);
    }

    // No scheme reported (or Qt older than 6.5): the system window colour decides.
    void unknownSchemeFollowsWindowColour_data()
    {
        QTest::addColumn<QColor>("systemWindow");
        QTest::addColumn<Flavour>("flavour");

        QTest::newRow("Breeze Dark") << QColor("#202326") << Flavour::Mocha;
        QTest::newRow("Adwaita dark") << QColor("#353535") << Flavour::Mocha;
        QTest::newRow("Breeze") << QColor("#eff0f1") << Flavour::Latte;
        QTest::newRow("Fusion") << QColor("#efefef") << Flavour::Latte;
    }

    void unknownSchemeFollowsWindowColour()
    {
        QFETCH(QColor, systemWindow);
        QFETCH(Flavour, flavour);

        QCOMPARE(themeFor(ColourScheme::Unknown, systemWindow).flavour, flavour);
    }

    // Active and inactive windows look the same.
    void paletteRoleHasFlavourColour_data()
    {
        QTest::addColumn<QPalette>("palette");
        QTest::addColumn<QPalette::ColorRole>("role");
        QTest::addColumn<QColor>("colour");

        addRoleRows("Latte", latteTheme(), latte);
        addRoleRows("Mocha", mochaTheme(), mocha);
    }

    void paletteRoleHasFlavourColour()
    {
        QFETCH(QPalette, palette);
        QFETCH(QPalette::ColorRole, role);
        QFETCH(QColor, colour);

        QCOMPARE(palette.color(QPalette::Active, role), colour);
        QCOMPARE(palette.color(QPalette::Inactive, role), colour);
    }

    // Disabled text is Overlay 0 in every text role; the surfaces stay the same.
    void disabledTextIsDimmed_data()
    {
        QTest::addColumn<QPalette>("palette");
        QTest::addColumn<QPalette::ColorRole>("role");
        QTest::addColumn<QColor>("colour");

        for (const auto &[name, theme, c] : { std::tuple{ "Latte", latteTheme(), latte }, std::tuple{ "Mocha", mochaTheme(), mocha } }) {
            QTest::addRow("%s WindowText", name) << theme.palette << QPalette::WindowText << c.overlay0;
            QTest::addRow("%s Text", name) << theme.palette << QPalette::Text << c.overlay0;
            QTest::addRow("%s ButtonText", name) << theme.palette << QPalette::ButtonText << c.overlay0;
            QTest::addRow("%s PlaceholderText", name) << theme.palette << QPalette::PlaceholderText << c.overlay0;
            QTest::addRow("%s Window", name) << theme.palette << QPalette::Window << c.base;
            QTest::addRow("%s Base", name) << theme.palette << QPalette::Base << c.mantle;
            QTest::addRow("%s Button", name) << theme.palette << QPalette::Button << c.surface0;
        }
    }

    void disabledTextIsDimmed()
    {
        QFETCH(QPalette, palette);
        QFETCH(QPalette::ColorRole, role);
        QFETCH(QColor, colour);

        QCOMPARE(palette.color(QPalette::Disabled, role), colour);
    }

    // Labels such as "Portal" are softer than the status text.
    void secondaryTextIsSubtext0()
    {
        QCOMPARE(latteTheme().secondaryText, latte.subtext0);
        QCOMPARE(mochaTheme().secondaryText, mocha.subtext0);
    }

    // Green when connected, Yellow in progress, Overlay 1 when not connected; the
    // outline and the symbol are Base, as text on an accent colour.
    void shieldColours()
    {
        for (const auto &[theme, c] : { std::pair{ latteTheme(), latte }, std::pair{ mochaTheme(), mocha } }) {
            QCOMPARE(theme.shields.connected, c.green);
            QCOMPARE(theme.shields.inProgress, c.yellow);
            QCOMPARE(theme.shields.notConnected, c.overlay1);
            QCOMPARE(theme.shields.mark, c.base);
        }
    }

    // Blue with Base text, Lavender on hover, Surface 1 with Overlay 1 text when disabled.
    void buttonColours()
    {
        for (const auto &[theme, c] : { std::pair{ latteTheme(), latte }, std::pair{ mochaTheme(), mocha } }) {
            QCOMPARE(theme.button.background, c.blue);
            QCOMPARE(theme.button.text, c.base);
            QCOMPARE(theme.button.hoverBackground, c.lavender);
            QCOMPARE(theme.button.disabledBackground, c.surface1);
            QCOMPARE(theme.button.disabledText, c.overlay1);
        }
    }
};

QTEST_GUILESS_MAIN(TestTheme)
#include "tst_theme.moc"
