#ifndef THEME_H
#define THEME_H

#include <QtGui/QColor>
#include <QtGui/QPalette>

// The two Catppuccin flavours the client uses: Latte on a light desktop, Mocha on a dark one.
enum class Flavour {
    Latte,
    Mocha
};

// The colours the shields are drawn in, in the window and in the tray.
struct ShieldColours {
    QColor connected;
    QColor inProgress;
    QColor notConnected;
    QColor mark;  // the outline and the symbol (check, "!") on the shield's colour
};

// The colours of the main button (Connect, Disconnect and the in-progress texts).
struct ButtonColours {
    QColor background;
    QColor text;
    QColor hoverBackground;
    QColor disabledBackground;
    QColor disabledText;
};

// Everything the client colours, for one flavour.
struct Theme {
    Flavour flavour;
    QPalette palette;        // the whole application's palette
    QColor secondaryText;    // labels such as "Portal", "Gateway" and "Active for"
    ShieldColours shields;
    ButtonColours button;
};

// The theme for the desktop's colour scheme and its system palette's window colour,
// which decides when the scheme is Unknown. Pure: no widget or application object is
// needed, so it can be tested alone.
Theme themeFor(Qt::ColorScheme scheme, const QColor &systemWindow);

#endif // THEME_H
