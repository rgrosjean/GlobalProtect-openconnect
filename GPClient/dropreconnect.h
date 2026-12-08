#ifndef DROPRECONNECT_H
#define DROPRECONNECT_H

#include <array>
#include <optional>

#include <QtCore/QtGlobal>

#include "connectionstate.h"
#include "servicerestart.h"

// When openconnect exits on its own while the Tunnel was up (the Gateway dropped the
// session, the network went away), the client starts the Connect flow again by itself,
// as a click on Connect would. The attempts run this long after the drop: a network
// still coming back gets more than one try. Proposed defaults, to tune once a real
// drop shows they are wrong.
constexpr std::array<qint64, 3> dropReconnectDelaysMs { 5000, 30000, 120000 };
constexpr int dropReconnectAttempts = int(dropReconnectDelaysMs.size());

// A service restart also drops the Tunnel, and is reconnected by the client once the
// new service owns the name (see servicerestart.h). Its old owner goes away within
// serviceRestartTimeLimitMs of the drop: no attempt runs before that, and an owner
// lost stops the attempts, so a restart is never reconnected twice.
static_assert(dropReconnectDelaysMs[0] >= serviceRestartTimeLimitMs);

// The reconnect after one drop.
struct DropReconnect {
    bool active { false };       // the drop gets reconnect attempts, none has stopped them
    qint64 droppedAtMs { 0 };    // when disconnected() arrived
    int attemptsStarted { 0 };
    bool loginPrompted { false };  // an attempt showed a login window or dialog
};

// The reconnect once disconnected() arrived in the given state. Only a drop the user
// did not ask for gets one (see watchTunnelDrop). While the current reconnect is
// active, disconnected() is one of its attempts failing, not a new drop: the attempts
// go on and never start over.
DropReconnect reconnectAfterDrop(const DropReconnect &current, ConnectionState stateAtDrop, bool quitting, qint64 nowMs);

// When the next attempt runs, on the same clock as droppedAtMs; none when the
// attempts have stopped. Each attempt that fails waits for the next one.
std::optional<qint64> nextAttemptAtMs(const DropReconnect &reconnect);

// The window state once the Tunnel dropped or an attempt failed: Reconnecting while an
// attempt is left, else Not Connected.
ConnectionState stateWithoutTunnel(const DropReconnect &reconnect);

// The reconnect once its next attempt started.
DropReconnect afterAttemptStarted(const DropReconnect &reconnect);

// The reconnect once an attempt showed a login prompt (SAML, a rejected cookie, a
// challenge). That attempt goes on as a click on Connect would, and is the last: the
// user should not get a login window every few minutes while away.
DropReconnect afterLoginPrompted(const DropReconnect &reconnect);

// The attempts also stop, by GPClient clearing the reconnect, at a user action
// (Connect, Disconnect, Sign Out, Reset, Quit; a Gateway switch cannot start while the
// window shows Reconnecting) and once the service name lost its owner (a restart is
// reconnected once the new service is up, a stopped service not at all).

// Whether the pending attempt runs at nowMs: the attempts have not stopped, the
// restart time limit has passed since the drop, the window still waits for it on
// Reconnecting, and the service name has an owner (the service is DBus-activatable,
// so a call without one would start it again).
bool attemptRuns(const DropReconnect &reconnect, ConnectionState stateNow, bool serviceHasOwner, qint64 nowMs);

// What a Portal login failure (prelogin or Portal Config) does.
enum class AfterPortalFailure {
    TryPortalAsGateway,  // the Portal field may name a Gateway: log in to it as one
    EndConnect           // the Connect fails with the error
};

// A Gateway switch knows the Portal works as a Portal. So does an attempt of the
// reconnect after a drop, whose Portal failure is the network still being down:
// treating the Portal as a Gateway would replace the Gateway it was connected to.
AfterPortalFailure afterPortalFailure(ConnectionState state, ConnectStart start);

// What a click on the main button or the tray's Connect action does.
enum class ConnectRequest {
    Connect,
    Disconnect,       // stops openconnect
    CancelReconnect,  // no openconnect runs: cancels the pending attempt, Not Connected
    Ignore            // a login, connection or disconnection is in progress
};

// The request for a click in the given state, with or without an attempt pending.
ConnectRequest connectRequestFor(ConnectionState state, bool attemptPending);

#endif // DROPRECONNECT_H
