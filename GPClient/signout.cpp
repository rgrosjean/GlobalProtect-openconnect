#include "signout.h"

SignOutStep signOutStepFor(ConnectionState state)
{
    switch (state) {
    case ConnectionState::Connected:
    case ConnectionState::Reconnecting:
        return SignOutStep::StopTunnelAndLogOut;
    case ConnectionState::Disconnecting:
        return SignOutStep::WaitForTunnelEnd;
    case ConnectionState::Disconnected:
        return SignOutStep::PostLogout;
    default:
        return SignOutStep::Ignore;
    }
}

bool signOutEnabled(ConnectionState state, bool cookieSaved)
{
    switch (signOutStepFor(state)) {
    case SignOutStep::StopTunnelAndLogOut:
        return true;
    case SignOutStep::WaitForTunnelEnd:
    case SignOutStep::PostLogout:
        return cookieSaved;
    default:
        return false;
    }
}

QStringList runSignOut(SignOutStep step, const QStringList &gateways, const SignOutCalls &calls)
{
    if (step == SignOutStep::StopTunnelAndLogOut) {
        if (!calls.signOut()) {
            calls.disconnect();
        }
    } else if (step != SignOutStep::PostLogout) {
        return {};
    }

    QStringList notDeleted;
    for (const QString &address : gateways) {
        if (step == SignOutStep::PostLogout) {
            const QString cookie = calls.savedCookie(address);
            if (!cookie.isEmpty()) {
                calls.postLogout(address, cookie);
            }
        }
        if (!calls.deleteCookie(address)) {
            notDeleted << address;
        }
    }
    return notDeleted;
}
