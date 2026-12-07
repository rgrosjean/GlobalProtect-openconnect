#ifndef SIGNOUT_H
#define SIGNOUT_H

#include <functional>

#include <QtCore/QString>
#include <QtCore/QStringList>

#include "connectionstate.h"

// Sign Out ends the Gateway session on purpose and leaves no usable Gateway Auth
// Cookie on the machine, unlike Disconnect, which keeps it (see savedcookie.h). These
// are the decisions; the keychain, DBus and network calls stay in GPClient.

// What Sign Out does in a state.
enum class SignOutStep {
    StopTunnelAndLogOut,  // signOut(): openconnect logs out; then delete every saved cookie
    WaitForTunnelEnd,     // a Disconnect is under way: PostLogout once openconnect exited
    PostLogout,           // no Tunnel: post logout.esp per saved cookie, delete each whatever the answer
    Ignore                // a login, connection or Gateway switch is under way
};

SignOutStep signOutStepFor(ConnectionState state);

// Sign Out is greyed out when there is nothing to sign out of: no Tunnel up and no
// saved cookie. It is also greyed out while it would be ignored.
bool signOutEnabled(ConnectionState state, bool cookieSaved);

// The calls Sign Out makes to gpservice, the keychain and the Gateways.
struct SignOutCalls {
    std::function<bool()> signOut;      // gpservice signOut(); false when the service has none or failed
    std::function<void()> disconnect;   // gpservice disconnect(), which logs out in an old gpservice
    std::function<QString(const QString &address)> savedCookie;  // empty when none is saved
    std::function<void(const QString &address, const QString &cookie)> postLogout;  // answer not awaited
    std::function<bool(const QString &address)> deleteCookie;    // false when the keychain failed
};

// Runs a StopTunnelAndLogOut or PostLogout step for the Gateways that may have a
// saved cookie, and does nothing for the other steps. Every cookie is deleted without
// waiting for a Gateway's answer, so a Gateway that can't be reached still leaves no
// usable cookie behind. An old gpservice without signOut() gets disconnect(), which
// logs out there. Returns the Gateways whose cookie the keychain failed to delete.
QStringList runSignOut(SignOutStep step, const QStringList &gateways, const SignOutCalls &calls);

#endif // SIGNOUT_H
