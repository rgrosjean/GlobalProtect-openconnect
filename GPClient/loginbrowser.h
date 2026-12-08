#ifndef LOGINBROWSER_H
#define LOGINBROWSER_H

#include <QtCore/QString>

// Pure helpers of the SAML and CAS Login in the External Browser.
namespace loginbrowser {

// The URL scheme the Portal or Gateway hands the login result back with.
inline constexpr const char *CALLBACK_SCHEME = "globalprotectcallback";

// Whether a gpclient argument is a globalprotectcallback URL, which the desktop
// passes when the External Browser ends a login, rather than a Portal address.
bool isCallbackUrl(const QString &argument);

}

#endif // LOGINBROWSER_H
