#include "theme.h"

namespace {

// The Catppuccin colours the client uses, copied from Catppuccin's published palette
// (palette.json of https://github.com/catppuccin/palette).
// Catppuccin is Copyright (c) 2021 Catppuccin, released under the MIT License.
struct Catppuccin {
    QColor text;
    QColor subtext0;
    QColor overlay1;
    QColor overlay0;
    QColor surface2;
    QColor surface1;
    QColor surface0;
    QColor base;
    QColor mantle;
    QColor crust;
    QColor blue;
    QColor lavender;
    QColor green;
    QColor yellow;
};

const Catppuccin latte{
    QColor(0x4c, 0x4f, 0x69),  // Text
    QColor(0x6c, 0x6f, 0x85),  // Subtext 0
    QColor(0x8c, 0x8f, 0xa1),  // Overlay 1
    QColor(0x9c, 0xa0, 0xb0),  // Overlay 0
    QColor(0xac, 0xb0, 0xbe),  // Surface 2
    QColor(0xbc, 0xc0, 0xcc),  // Surface 1
    QColor(0xcc, 0xd0, 0xda),  // Surface 0
    QColor(0xef, 0xf1, 0xf5),  // Base
    QColor(0xe6, 0xe9, 0xef),  // Mantle
    QColor(0xdc, 0xe0, 0xe8),  // Crust
    QColor(0x1e, 0x66, 0xf5),  // Blue
    QColor(0x72, 0x87, 0xfd),  // Lavender
    QColor(0x40, 0xa0, 0x2b),  // Green
    QColor(0xdf, 0x8e, 0x1d),  // Yellow
};

const Catppuccin mocha{
    QColor(0xcd, 0xd6, 0xf4),  // Text
    QColor(0xa6, 0xad, 0xc8),  // Subtext 0
    QColor(0x7f, 0x84, 0x9c),  // Overlay 1
    QColor(0x6c, 0x70, 0x86),  // Overlay 0
    QColor(0x58, 0x5b, 0x70),  // Surface 2
    QColor(0x45, 0x47, 0x5a),  // Surface 1
    QColor(0x31, 0x32, 0x44),  // Surface 0
    QColor(0x1e, 0x1e, 0x2e),  // Base
    QColor(0x18, 0x18, 0x25),  // Mantle
    QColor(0x11, 0x11, 0x1b),  // Crust
    QColor(0x89, 0xb4, 0xfa),  // Blue
    QColor(0xb4, 0xbe, 0xfe),  // Lavender
    QColor(0xa6, 0xe3, 0xa1),  // Green
    QColor(0xf9, 0xe2, 0xaf),  // Yellow
};

Flavour pickFlavour(ColourScheme scheme, const QColor &systemWindow)
{
    switch (scheme) {
    case ColourScheme::Dark:
        return Flavour::Mocha;
    case ColourScheme::Light:
        return Flavour::Latte;
    case ColourScheme::Unknown:
        break;
    }
    return systemWindow.lightness() < 128 ? Flavour::Mocha : Flavour::Latte;
}

QPalette paletteFrom(const Catppuccin &c)
{
    QPalette p;
    // Every role in every group is set, so nothing is left from the system palette.
    const QPalette::ColorGroup groups[] = { QPalette::Active, QPalette::Inactive, QPalette::Disabled };
    for (const QPalette::ColorGroup group : groups) {
        p.setColor(group, QPalette::Window, c.base);
        p.setColor(group, QPalette::WindowText, c.text);
        p.setColor(group, QPalette::Text, c.text);
        p.setColor(group, QPalette::ButtonText, c.text);
        p.setColor(group, QPalette::BrightText, c.text);
        p.setColor(group, QPalette::Base, c.mantle);
        p.setColor(group, QPalette::AlternateBase, c.crust);
        p.setColor(group, QPalette::Button, c.surface0);
        p.setColor(group, QPalette::Light, c.surface2);
        p.setColor(group, QPalette::Midlight, c.surface2);
        p.setColor(group, QPalette::Mid, c.surface1);
        p.setColor(group, QPalette::Dark, c.crust);
        p.setColor(group, QPalette::Shadow, c.crust);
        p.setColor(group, QPalette::PlaceholderText, c.overlay1);
        // The guide suggests a translucent Overlay 2 for selections, but Qt paints
        // selected menu and list items with Highlight: solid Blue reads better there.
        p.setColor(group, QPalette::Highlight, c.blue);
        p.setColor(group, QPalette::HighlightedText, c.base);
        p.setColor(group, QPalette::Link, c.blue);
        p.setColor(group, QPalette::LinkVisited, c.lavender);
        p.setColor(group, QPalette::ToolTipBase, c.surface0);
        p.setColor(group, QPalette::ToolTipText, c.text);
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
        p.setColor(group, QPalette::Accent, c.blue);
#endif
    }
    p.setColor(QPalette::Disabled, QPalette::WindowText, c.overlay0);
    p.setColor(QPalette::Disabled, QPalette::Text, c.overlay0);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, c.overlay0);
    p.setColor(QPalette::Disabled, QPalette::BrightText, c.overlay0);
    p.setColor(QPalette::Disabled, QPalette::PlaceholderText, c.overlay0);
    return p;
}

} // namespace

Theme themeFor(ColourScheme scheme, const QColor &systemWindow)
{
    const Flavour flavour = pickFlavour(scheme, systemWindow);
    const Catppuccin &c = flavour == Flavour::Mocha ? mocha : latte;
    return {
        flavour,
        paletteFrom(c),
        c.subtext0,
        { c.green, c.yellow, c.overlay1, c.base },
        { c.blue, c.base, c.lavender, c.surface1, c.overlay1 },
    };
}
