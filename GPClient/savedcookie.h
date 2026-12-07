#ifndef SAVEDCOOKIE_H
#define SAVEDCOOKIE_H

#include <QtCore/QString>

// The Gateway Auth Cookie of the last Gateway login is saved in the system keychain,
// one per Gateway, and opens the next Tunnel to that Gateway without a login: a
// Disconnect stops openconnect without logging out, so the cookie stays usable until
// the Gateway session ends. These are the decisions around it; the keychain and DBus
// calls stay in GPClient.

// The keychain key of the cookie saved for a Gateway address.
QString savedCookieKey(const QString &gatewayAddress);

// How a Connect gets the Gateway Auth Cookie for its Tunnel.
enum class GatewayAuth {
    UseSavedCookie,  // open the Tunnel with the cookie saved for the Gateway
    LogIn            // run the Gateway login for a fresh cookie
};

// A Connect uses the saved cookie unless there is none or the Gateway already
// rejected it during this Connect: then it logs in, even if the cookie could not be
// deleted, so a rejected cookie is tried once.
GatewayAuth gatewayAuthFor(const QString &savedCookie, bool savedCookieRejected);

// Whether an openconnect output line says the Gateway rejected the Gateway Auth
// Cookie, as openconnect 9.12 prints it before exiting.
bool isCookieRejection(const QString &line);

// One openconnect process, from the client's call to connect() to disconnected().
struct TunnelRun {
    QString gatewayAddress;         // the Gateway whose cookie opened the Tunnel
    bool savedCookie { false };     // opened with the saved cookie, not a fresh login
    bool cameUp { false };          // connected() arrived
    bool cookieRejected { false };  // openconnect printed a rejection line
};

// What the client does with the Gateway's saved cookie once a Tunnel run ended.
enum class AfterTunnelEnd {
    KeepCookie,           // nothing was rejected: the cookie opens the next Tunnel
    DeleteCookie,         // the cookie is dead, the Connect is over
    DeleteCookieAndLogIn  // the saved cookie never opened the Tunnel: log in within the same Connect
};

// A rejected cookie is always deleted. The Connect goes on into the login only when
// the rejected cookie was the saved one and the Tunnel never came up, and the user is
// not quitting. A fresh cookie that is rejected ends the Connect, so one Connect runs
// the login at most once.
AfterTunnelEnd afterTunnelEnded(const TunnelRun &run, bool quitting);

#endif // SAVEDCOOKIE_H
