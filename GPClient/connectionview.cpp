#include "connectionview.h"

#include <QtCore/QFile>
#include <QtGui/QPainter>
#include <QtSvg/QSvgRenderer>

namespace {

// While work is in progress the button shows the state and cannot be clicked,
// so a second click cannot start a second login.
ConnectionView inProgress(const QString &text, VisibleView view)
{
    return { text, Shield::InProgress, text, false, view, {} };
}

// "Active for hh:mm:ss"; hours keep counting past 24.
QString activeFor(qint64 seconds)
{
    return QString("Active for %1:%2:%3")
        .arg(seconds / 3600, 2, 10, QChar('0'))
        .arg(seconds / 60 % 60, 2, 10, QChar('0'))
        .arg(seconds % 60, 2, 10, QChar('0'));
}

} // namespace

ConnectionView presentConnection(ConnectionState state, qint64 tunnelSeconds)
{
    switch (state) {
    case ConnectionState::Authenticating:
        return inProgress("Authenticating...", VisibleView::Disconnected);
    case ConnectionState::Connecting:
        return inProgress("Connecting...", VisibleView::Disconnected);
    case ConnectionState::Connected:
        return { "Connected", Shield::Connected, "Disconnect", true, VisibleView::Connected, activeFor(tunnelSeconds) };
    case ConnectionState::Disconnecting:
        return inProgress("Disconnecting...", VisibleView::Connected);
    case ConnectionState::SwitchingGateway:
        return inProgress("Switching Gateway...", VisibleView::Connected);
    case ConnectionState::Reconnecting:
        // Disconnect stays available, so the user can stop openconnect's retries.
        return { "Reconnecting...", Shield::InProgress, "Disconnect", true, VisibleView::Connected, {} };
    case ConnectionState::Disconnected:
        break;
    }
    return { "Not Connected", Shield::NotConnected, "Connect", true, VisibleView::Disconnected, {} };
}

GatewayChoice presentGateways(const QList<GPGateway> &gateways, const GPGateway &currentGateway, ConnectionState state)
{
    QList<GPGateway> listed = gateways;
    if (listed.isEmpty() && !currentGateway.name().isEmpty()) {
        listed.append(currentGateway);
    }

    QStringList names;
    QStringList addresses;
    for (const GPGateway &g : listed) {
        names.append(g.name());
        addresses.append(g.address());
    }

    // With a single Gateway (the Portal address used directly as a Gateway) there is
    // nothing to switch to; while the Tunnel goes down or moves, no new switch can start.
    const bool enabled = names.size() > 1 && state == ConnectionState::Connected;
    return { names, addresses, int(names.indexOf(currentGateway.name())), enabled };
}

GatewayPick gatewayPickFor(ConnectionState state)
{
    switch (state) {
    case ConnectionState::Disconnected:
        return GatewayPick::Select;
    case ConnectionState::Connected:
        return GatewayPick::Switch;
    default:
        return GatewayPick::Ignore;
    }
}

SwitchLogin switchLoginFor(const QString &portalAuthCookie)
{
    return portalAuthCookie.isEmpty() ? SwitchLogin::PortalThenGateway : SwitchLogin::Gateway;
}

std::optional<GPGateway> findGateway(const QList<GPGateway> &gateways, const QString &name)
{
    for (const GPGateway &g : gateways) {
        if (g.name() == name) {
            return g;
        }
    }
    return std::nullopt;
}

GPGateway switchTargetAfterPortalLogin(const QList<GPGateway> &portalConfigGateways, const QString &pickedName, const GPGateway &preferred)
{
    return findGateway(portalConfigGateways, pickedName).value_or(preferred);
}

bool switchTimeoutRestoresPreviousGateway(ConnectionState stateAfterTimeout)
{
    return stateAfterTimeout == ConnectionState::Connected
        || stateAfterTimeout == ConnectionState::Connecting
        || stateAfterTimeout == ConnectionState::Reconnecting;
}

bool switchTimeoutKeepsWaiting(ConnectionState stateFromVpn, int waitsSoFar)
{
    // With the 30-second timer, the old Tunnel gets 90 seconds in all to close.
    const int maxWaits = 2;
    return stateFromVpn == ConnectionState::Disconnecting && waitsSoFar < maxWaits;
}

QImage renderShield(Shield shield, const ShieldColours &colours, const QSize &size)
{
    QString resource = ":/images/shield_not_connected.svg";
    QColor body = colours.notConnected;
    switch (shield) {
    case Shield::Connected:
        resource = ":/images/shield_connected.svg";
        body = colours.connected;
        break;
    case Shield::InProgress:
        resource = ":/images/shield_in_progress.svg";
        body = colours.inProgress;
        break;
    case Shield::NotConnected:
        break;
    }

    // The SVGs are drawn in black (the shield) and white (outline and mark), and
    // take the flavour's colours here, so one SVG per shield serves both flavours.
    QFile file(resource);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    QByteArray svg = file.readAll();
    svg.replace("\"black\"", '"' + body.name().toLatin1() + '"');
    svg.replace("\"white\"", '"' + colours.mark.name().toLatin1() + '"');

    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    QSvgRenderer(svg).render(&painter);
    return image;
}
