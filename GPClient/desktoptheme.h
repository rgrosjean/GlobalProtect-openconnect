#ifndef DESKTOPTHEME_H
#define DESKTOPTHEME_H

#include <QtCore/QObject>
#include <QtCore/QTimer>

#include "theme.h"

// Applies the Catppuccin theme that matches the desktop to the whole application,
// and again whenever the desktop switches between light and dark.
//
// The palette is set for every widget class rather than as the application palette,
// so QGuiApplication::palette() keeps the desktop's palette: the flavour is always
// picked from the desktop, never from the client's own colours.
class DesktopTheme : public QObject
{
    Q_OBJECT

public:
    // Applies the theme at once, so the first windows already show it.
    explicit DesktopTheme(QObject *parent = nullptr);

    const Theme &current() const { return theme; }

signals:
    // The flavour changed and the new palette is in place; the window recolours
    // what the palette does not cover (shields, tray icon, button, labels).
    void changed(const Theme &theme);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    Theme theme;
    QTimer *pendingUpdate;  // coalesces the palette events of one desktop change

    static Theme fromDesktop();
    void update();
    static void apply(const Theme &theme);
};

#endif // DESKTOPTHEME_H
