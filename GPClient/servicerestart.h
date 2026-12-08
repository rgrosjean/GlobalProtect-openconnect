#ifndef SERVICERESTART_H
#define SERVICERESTART_H

#include <QtCore/QtGlobal>

#include "connectionstate.h"

// How long after disconnected() the GPService name may get its new owner for the
// drop to count as a service restart. A restart takes well under a second.
constexpr qint64 serviceRestartTimeLimitMs = 5000;

// A Tunnel drop the client watches to tell a service restart from other drops.
// When gpservice restarts, the old service stops openconnect and reports
// disconnected(), then its bus name loses its owner and gets a new one.
struct TunnelDrop {
    bool watched { false };      // the Tunnel was up and the user did not take it down
    qint64 droppedAtMs { 0 };    // when disconnected() arrived
    bool ownerLost { false };    // the service name lost its owner after the drop
};

// The drop to watch when disconnected() arrives in the given state. A Disconnect
// click or a Gateway switch has already left Connected and Reconnecting, and Quit
// sets `quitting`, so only a drop the user did not ask for is watched.
TunnelDrop watchTunnelDrop(ConnectionState stateAtDrop, bool quitting, qint64 nowMs);

// The watched drop once the service name has lost its owner.
TunnelDrop afterServiceOwnerLost(const TunnelDrop &drop);

// Whether the client reconnects when the service name gets a new owner: the drop
// was watched, the old owner went away after it, the new one came within the time
// limit, and the user has not started anything since (the window is still on
// Not Connected). Once the new owner came, the client forgets the drop (a default
// TunnelDrop), whether or not it reconnected: one restart gets at most one reconnect.
bool reconnectsAfterServiceRestart(const TunnelDrop &drop, ConnectionState stateNow, qint64 newOwnerAtMs);

// Who started the Connect flow whose login just succeeded.
enum class ConnectStart {
    User,                  // a click on Connect, the tray or --now
    ReconnectAfterRestart, // the reconnect after a service restart
    ReconnectAfterDrop     // an attempt of the reconnect after openconnect exited (dropreconnect.h)
};

// Whether the client asks the service to connect once the login succeeded. The
// service is DBus-activatable, so a call while its name has no owner starts it
// again: a reconnect, which the user did not ask for, does not call it then
// (the service was stopped during the login, which can take minutes with SAML).
bool connectCallsService(ConnectStart start, bool serviceHasOwner);

#endif // SERVICERESTART_H
