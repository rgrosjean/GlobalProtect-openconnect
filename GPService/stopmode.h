#ifndef STOPMODE_H
#define STOPMODE_H

// Why gpservice stops openconnect.
enum class StopRequest {
    Disconnect,   // the client's disconnect(): end the Tunnel, keep the Gateway session
    SignOut,      // the client's signOut(): end the Tunnel and log out of the Gateway
    ServiceStop,  // gpservice got SIGTERM, SIGINT, SIGQUIT or SIGHUP (upgrade, restart, shutdown)
};

// The signal that makes openconnect stop as the request asks. openconnect 9.12
// detaches on SIGHUP without logging out, so the Gateway Auth Cookie stays usable,
// and logs out of the Gateway (logout.esp) on SIGTERM.
int openconnectStopSignal(StopRequest request);

#endif // STOPMODE_H
