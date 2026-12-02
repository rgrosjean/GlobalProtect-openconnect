#ifndef CONNECTIONSTATE_H
#define CONNECTIONSTATE_H

// Where the client is in its connection lifecycle. The window holds exactly one.
enum class ConnectionState {
    Disconnected,
    Authenticating,
    Connecting,
    Connected,
    Disconnecting,
    SwitchingGateway,
    Reconnecting  // the Tunnel was lost and openconnect is trying to get it back
};

#endif // CONNECTIONSTATE_H
