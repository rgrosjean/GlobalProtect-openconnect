#include "dropreconnect.h"

DropReconnect reconnectAfterDrop(const DropReconnect &current, ConnectionState stateAtDrop, bool quitting, qint64 nowMs)
{
    if (current.active) {
        return current;
    }
    return { watchTunnelDrop(stateAtDrop, quitting, nowMs).watched, nowMs };
}

std::optional<qint64> nextAttemptAtMs(const DropReconnect &reconnect)
{
    if (!reconnect.active || reconnect.loginPrompted || reconnect.attemptsStarted >= dropReconnectAttempts) {
        return std::nullopt;
    }
    return reconnect.droppedAtMs + dropReconnectDelaysMs[reconnect.attemptsStarted];
}

ConnectionState stateWithoutTunnel(const DropReconnect &reconnect)
{
    return nextAttemptAtMs(reconnect) ? ConnectionState::Reconnecting : ConnectionState::Disconnected;
}

DropReconnect afterAttemptStarted(const DropReconnect &reconnect)
{
    DropReconnect started = reconnect;
    ++started.attemptsStarted;
    return started;
}

DropReconnect afterLoginPrompted(const DropReconnect &reconnect)
{
    DropReconnect prompted = reconnect;
    prompted.loginPrompted = true;
    return prompted;
}

bool attemptRuns(const DropReconnect &reconnect, ConnectionState stateNow, bool serviceHasOwner, qint64 nowMs)
{
    return nextAttemptAtMs(reconnect).has_value()
        && nowMs - reconnect.droppedAtMs >= serviceRestartTimeLimitMs
        && stateNow == ConnectionState::Reconnecting
        && serviceHasOwner;
}

AfterPortalFailure afterPortalFailure(ConnectionState state, ConnectStart start)
{
    if (state == ConnectionState::SwitchingGateway || start == ConnectStart::ReconnectAfterDrop) {
        return AfterPortalFailure::EndConnect;
    }
    return AfterPortalFailure::TryPortalAsGateway;
}

ConnectRequest connectRequestFor(ConnectionState state, bool attemptPending)
{
    switch (state) {
    case ConnectionState::Disconnected:
        return ConnectRequest::Connect;
    case ConnectionState::Connected:
    case ConnectionState::Reconnecting:
        return attemptPending ? ConnectRequest::CancelReconnect : ConnectRequest::Disconnect;
    default:
        return ConnectRequest::Ignore;
    }
}
