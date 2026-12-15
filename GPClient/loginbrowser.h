#ifndef LOGINBROWSER_H
#define LOGINBROWSER_H

#include <QtCore/QMetaType>
#include <QtCore/QList>
#include <QtCore/QString>
#include <QtCore/QStringList>

// Pure helpers of the SAML and CAS Login in the External Browser.
namespace loginbrowser {

// The URL scheme the Portal or Gateway hands the login result back with.
inline constexpr const char *CALLBACK_SCHEME = "globalprotectcallback";

// Whether a gpclient argument is a globalprotectcallback URL, which the desktop
// passes when the External Browser ends a login, rather than a Portal address.
bool isCallbackUrl(const QString &argument);

// The settings key of "Log in with the default browser": SAML and CAS Logins run in
// the External Browser when true.
inline constexpr const char *SETTING_KEY = "externalBrowserLogin";
inline constexpr const char *COMMAND_KEY = "externalBrowserCommand";

struct Browser {
    QString name;
    QString exec;
};

// The browsers among the desktop files in dirs, given in XDG order (most important first).
// desktops: the names in XDG_CURRENT_DESKTOP, matched against OnlyShowIn and NotShowIn.
QList<Browser> installedBrowsers(const QStringList &dirs, const QStringList &desktops = {});
// The program and arguments of a desktop file Exec line that open url.
QStringList launchArguments(const QString &exec, const QString &url);
// Starts the browser of an Exec line on url; false if it could not be started.
bool startBrowser(const QString &exec, const QString &url);

enum class PreloginTarget { Portal, Gateway };

// The default-browser value of a Prelogin request.
QString preloginDefaultBrowser(PreloginTarget target, bool externalBrowser);

}

Q_DECLARE_METATYPE(loginbrowser::PreloginTarget)

#endif // LOGINBROWSER_H
