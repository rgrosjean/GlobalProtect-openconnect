#include "desktoptheme.h"

#include <QtCore/QEvent>
#include <QtGui/QGuiApplication>
#include <QtGui/QStyleHints>
#include <QtWidgets/QApplication>
#include <QtWidgets/QToolTip>
#include <plog/Log.h>

namespace {

// The widget classes Qt may give a palette of their own from the platform theme. An
// exact class name wins over "QWidget", so the theme's palette is set for each.
const char *const widgetClasses[] = {
    "QWidget",
    "QToolButton",
    "QAbstractButton",
    "QCheckBox",
    "QRadioButton",
    "QHeaderView",
    "QAbstractItemView",
    "QMessageBoxLabel",
    "QTabBar",
    "QLabel",
    "QGroupBox",
    "QMenu",
    "QMenuBar",
    "QTextEdit",
    "QTextControl",
    "QLineEdit",
};

const char *flavourName(Flavour flavour)
{
    return flavour == Flavour::Mocha ? "Mocha" : "Latte";
}

ColourScheme desktopColourScheme()
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    switch (QGuiApplication::styleHints()->colorScheme()) {
    case Qt::ColorScheme::Dark:
        return ColourScheme::Dark;
    case Qt::ColorScheme::Light:
        return ColourScheme::Light;
    default:
        break;
    }
#endif
    return ColourScheme::Unknown;
}

} // namespace

DesktopTheme::DesktopTheme(QObject *parent)
    : QObject(parent)
    , theme(fromDesktop())
    , pendingUpdate(new QTimer(this))
{
    apply(theme);
    LOGI << "Theme: Catppuccin " << flavourName(theme.flavour);

    // One desktop change sends several events; the theme is worked out once they are
    // all delivered, after Qt has finished updating its own palettes.
    pendingUpdate->setSingleShot(true);
    pendingUpdate->setInterval(0);
    connect(pendingUpdate, &QTimer::timeout, this, &DesktopTheme::update);

    qApp->installEventFilter(this);
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, pendingUpdate, qOverload<>(&QTimer::start));
#endif
}

// The application object receives ApplicationPaletteChange when the desktop palette
// changes, and also each time apply() sets the class palettes; update() then finds
// the theme in place and stops, so applying does not loop.
bool DesktopTheme::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == qApp && event->type() == QEvent::ApplicationPaletteChange) {
        pendingUpdate->start();
    }
    return QObject::eventFilter(watched, event);
}

Theme DesktopTheme::fromDesktop()
{
    return themeFor(desktopColourScheme(), QGuiApplication::palette().color(QPalette::Active, QPalette::Window));
}

void DesktopTheme::update()
{
    const Theme next = fromDesktop();
    // Qt may drop the class palettes when the desktop theme changes, even when the
    // flavour stays: the palette is set again whenever it is not the theme's.
    if (QApplication::palette("QWidget") != next.palette) {
        apply(next);
    }
    if (next.flavour != theme.flavour) {
        theme = next;
        LOGI << "Theme: switched to Catppuccin " << flavourName(theme.flavour);
        emit changed(theme);
    }
}

// Only the palette is set: the platform widget style stays.
void DesktopTheme::apply(const Theme &theme)
{
    for (const char *className : widgetClasses) {
        QApplication::setPalette(theme.palette, className);
    }
    QToolTip::setPalette(theme.palette);
}
