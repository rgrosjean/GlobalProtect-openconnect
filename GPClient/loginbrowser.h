#ifndef LOGINBROWSER_H
#define LOGINBROWSER_H

#include <QtCore/QMetaType>
#include <QtCore/QString>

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

enum class PreloginTarget { Portal, Gateway };

// The default-browser value of a Prelogin request.
QString preloginDefaultBrowser(PreloginTarget target, bool externalBrowser);

}

Q_DECLARE_METATYPE(loginbrowser::PreloginTarget)

#endif // LOGINBROWSER_H
