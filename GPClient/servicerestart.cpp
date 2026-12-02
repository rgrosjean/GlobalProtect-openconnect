#include "servicerestart.h"

TunnelDrop watchTunnelDrop(ConnectionState stateAtDrop, bool quitting, qint64 nowMs)
{
    const bool tunnelWasUp = stateAtDrop == ConnectionState::Connected || stateAtDrop == ConnectionState::Reconnecting;
    return { tunnelWasUp && !quitting, nowMs, false };
}

TunnelDrop afterServiceOwnerLost(const TunnelDrop &drop)
{
    TunnelDrop lost = drop;
    lost.ownerLost = true;
    return lost;
}

bool reconnectsAfterServiceRestart(const TunnelDrop &drop, ConnectionState stateNow, qint64 newOwnerAtMs)
{
    return drop.watched
        && drop.ownerLost
        && stateNow == ConnectionState::Disconnected
        && newOwnerAtMs - drop.droppedAtMs <= serviceRestartTimeLimitMs;
}

TunnelDrop afterNewServiceOwner(const TunnelDrop &)
{
    return {};
}

bool connectCallsService(ConnectStart start, bool serviceHasOwner)
{
    return start == ConnectStart::User || serviceHasOwner;
}
