#ifndef TUNNELEVENT_H
#define TUNNELEVENT_H

#include <QtCore/QString>

// What a line of openconnect output says about the Tunnel.
enum class TunnelEvent {
    None,        // nothing about the Tunnel state
    Configured,  // the Tunnel came up for the first time
    Lost,        // the Tunnel died; openconnect retries until --reconnect-timeout
    Recovered    // openconnect reached the Gateway again after a loss
};

// The status GPService reports over DBus, as the int returned by status().
enum VpnStatus {
    VpnNotConnected,
    VpnConnecting,
    VpnConnected,
    VpnDisconnecting,
    VpnReconnecting,  // the Tunnel was lost and openconnect is trying to get it back
};

// What to report after a status change, as a DBus signal.
enum class TunnelSignal {
    None,
    Connected,     // connected(): the Tunnel is up
    Recovered,     // connected(): openconnect got the lost Tunnel back
    Reconnecting   // reconnecting(): the Tunnel was lost
};

struct TunnelTransition {
    VpnStatus status;
    TunnelSignal signal;
};

// Pure mapping from one line of openconnect output (stdout or stderr) to a
// TunnelEvent. No QProcess or DBus dependency, so it can be tested alone.
TunnelEvent tunnelEventFor(const QString &line);

// The status and signal that follow an event while the status is `status`.
// A lost Tunnel is only reported once it was up, and a recovery only after a loss:
// the same messages are printed while the Tunnel first comes up.
TunnelTransition tunnelTransition(VpnStatus status, TunnelEvent event);

#endif // TUNNELEVENT_H
