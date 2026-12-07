#include "savedcookie.h"

QString savedCookieKey(const QString &gatewayAddress)
{
    return QStringLiteral("gateway-auth-cookie/") + gatewayAddress;
}

GatewayAuth gatewayAuthFor(const QString &savedCookie, bool savedCookieRejected)
{
    return savedCookie.isEmpty() || savedCookieRejected ? GatewayAuth::LogIn : GatewayAuth::UseSavedCookie;
}

// openconnect 9.12: main.c prints the first line for -EPERM, which gpst.c returns
// for an "Invalid authentication cookie" error and http.c for HTTP 401 and 403;
// http.c prints the second for HTTP 512, which ends in "Unknown error; exiting."
bool isCookieRejection(const QString &line)
{
    return line.contains(QLatin1String("Cookie was rejected by server"))
        || line.contains(QLatin1String("Unexpected 512 result from server"));
}

AfterTunnelEnd afterTunnelEnded(const TunnelRun &run, bool quitting)
{
    if (!run.cookieRejected) {
        return AfterTunnelEnd::KeepCookie;
    }
    if (run.savedCookie && !run.cameUp && !quitting) {
        return AfterTunnelEnd::DeleteCookieAndLogIn;
    }
    return AfterTunnelEnd::DeleteCookie;
}
