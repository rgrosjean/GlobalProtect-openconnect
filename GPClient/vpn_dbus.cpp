#include "vpn_dbus.h"

#include <plog/Log.h>

void VpnDbus::connect(const QString &preferredServer, const QList<QString> &servers, const QString &username, const QString &passwd) {
    inner->connect(preferredServer, username, passwd);
}

void VpnDbus::disconnect() {
    inner->disconnect();
}

// Waits for the answer, unlike disconnect(): an old gpservice answers that it has no
// signOut(), and the caller then disconnects instead. So does any other error, so the
// window does not wait for a Tunnel end that was never asked for; a gpservice that did
// act on signOut() ignores the second stop request.
bool VpnDbus::signOut() {
    QDBusPendingReply<> reply = inner->signOut();
    reply.waitForFinished();
    if (!reply.isError()) {
        return true;
    }
    if (reply.error().type() == QDBusError::UnknownMethod) {
        LOGW << "GPService has no signOut(), it is older than the client.";
    } else {
        LOGW << "GPService signOut() failed: " << reply.error().name() << " " << reply.error().message();
    }
    return false;
}

int VpnDbus::status() {
    return inner->status();
}
