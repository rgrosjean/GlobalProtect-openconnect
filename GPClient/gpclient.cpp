#include <QtWidgets/QToolButton>
#include <QtDBus/QDBusConnection>
#include <QtDBus/QDBusConnectionInterface>
#include <QtGui/QPainter>
#include <QtGui/QPixmap>
#include <QtGui/QIcon>
#include <plog/Log.h>

#include <utility>

#include <QtWidgets/QApplication>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMessageBox>

#include "gpclient.h"
#include "aboutinfo.h"
#include "version.h"
#include "gphelper.h"
#include "ui_gpclient.h"
#include "portalauthenticator.h"
#include "gatewayauthenticator.h"
#include "settingsdialog.h"
#include "gatewayauthenticatorparams.h"
#include "vpn_dbus.h"

using namespace gpclient::helper;

GPClient::GPClient(QWidget *parent, IVpn *vpn, const Theme &theme)
    : QMainWindow(parent)
    , ui(new Ui::GPClient)
    , vpn(vpn)
    , settingsDialog(new SettingsDialog(this))
    , theme(theme)
    , tunnelTimer(new QTimer(this))
    , switchTimeout(new QTimer(this))
    , serviceWatcher(new QDBusServiceWatcher(gpServiceName, QDBusConnection::systemBus(),
        QDBusServiceWatcher::WatchForRegistration | QDBusServiceWatcher::WatchForUnregistration, this))
{
    ui->setupUi(this);

    setWindowTitle("GlobalProtect");
    // Fixed width from the .ui file; the height follows the visible view (see showView).
    setFixedWidth(width());

    setupSettings();

    // Restore portal from the previous settings. Not through portal(QString): the
    // Gateway pickers it refills are created below, and filled from this Portal there.
    ui->portalInput->setText(settings::get("portal", "").toString());

    // DBus service setup
    QObject *ov = dynamic_cast<QObject*>(vpn);
    connect(ov, SIGNAL(connected()), this, SLOT(onVPNConnected()));
    connect(ov, SIGNAL(disconnected()), this, SLOT(onVPNDisconnected()));
    connect(ov, SIGNAL(reconnecting()), this, SLOT(onVPNReconnecting()));
    connect(ov, SIGNAL(error(QString)), this, SLOT(onVPNError(QString)));
    connect(ov, SIGNAL(logAvailable(QString)), this, SLOT(onVPNLogAvailable(QString)));
    clock.start();
    connect(serviceWatcher, &QDBusServiceWatcher::serviceUnregistered, this, &GPClient::onServiceOwnerLost);
    connect(serviceWatcher, &QDBusServiceWatcher::serviceRegistered, this, &GPClient::onServiceOwnerGained);
    QDBusConnectionInterface *bus = QDBusConnection::systemBus().interface();
    serviceHasOwner = bus && bus->isServiceRegistered(gpServiceName).value();

    // Connected view: the Gateway dropdown switches Gateway, the timer refreshes "Active for".
    connect(ui->gatewayInput, &QComboBox::activated, this, &GPClient::onGatewayInputActivated);
    tunnelTimer->setInterval(1000);
    connect(tunnelTimer, &QTimer::timeout, this, &GPClient::onTunnelTimerTick);
    switchTimeout->setSingleShot(true);
    switchTimeout->setInterval(30000);
    connect(switchTimeout, &QTimer::timeout, this, &GPClient::onSwitchTimeout);

    // Initialize the context menu of system tray.
    initSystemTrayIcon();
    setupActionsMenu();
    applyTheme(theme);
    initVpnStatus();

    // Centre once the height follows the visible view.
    gpclient::helper::moveCenter(this);
}

void GPClient::setupSettings()
{
    connect(settingsDialog, &QDialog::accepted, this, &GPClient::onSettingsAccepted);
}

namespace {

// Three dots drawn in the given colour: the "..." glyph is missing from many fonts.
QIcon ellipsisIcon(const QColor &colour)
{
    QPixmap pixmap(64, 64);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(colour);
    for (int i = 0; i < 3; ++i) {
        painter.drawEllipse(QPointF(14 + i * 18, 32), 5.5, 5.5);
    }
    return QIcon(pixmap);
}

} // namespace

// The "..." button in the top-right corner. Its entries reuse the tray's slots and its
// Switch Gateway submenu, so every action is reachable without a system tray.
void GPClient::setupActionsMenu()
{
    actionsButton = new QToolButton(this);
    actionsButton->setPopupMode(QToolButton::InstantPopup);
    actionsButton->setToolTip("Menu");
    actionsButton->setIconSize(QSize(20, 20));
    actionsButton->setFixedSize(QSize(28, 28));
    actionsButton->setStyleSheet("QToolButton::menu-indicator { image: none; }");
    actionsButton->move(width() - actionsButton->width() - 15, 15);

    actionsMenu = new QMenu(this);
    actionsMenu->addAction("Settings", this, &GPClient::openSettings);
    actionsMenu->addMenu(gatewaySwitchMenu);
    resetMenuAction = actionsMenu->addAction("Reset", this, &GPClient::reset);
    actionsMenu->addAction("About", this, &GPClient::showAbout);
    actionsMenu->addAction("Quit", this, &GPClient::quit);
    actionsButton->setMenu(actionsMenu);
    updateActionsIcon();
}

// The dots use the palette's button text colour, so they follow a light or dark theme.
void GPClient::updateActionsIcon()
{
    actionsButton->setIcon(ellipsisIcon(palette().buttonText().color()));
}

void GPClient::changeEvent(QEvent *event)
{
    QMainWindow::changeEvent(event);
    // Palette events can arrive while setupUi() runs, before the button exists.
    if (actionsButton && (event->type() == QEvent::PaletteChange || event->type() == QEvent::ApplicationPaletteChange)) {
        updateActionsIcon();
    }
}

void GPClient::showAbout()
{
    QMessageBox::about(this, "About GlobalProtect", aboutHtml(VERSION));
}

void GPClient::openSettings()
{
    settingsDialog->setClientos(clientos());
    settingsDialog->setOsVersion(settings::get("os-version", QSysInfo::prettyProductName()).toString());
    settingsDialog->show();
}

void GPClient::onSettingsAccepted()
{
    settings::save("clientos", settingsDialog->clientos());
    settings::save("os-version", settingsDialog->osVersion());
}

void GPClient::on_connectButton_clicked()
{
    doConnect();
}

void GPClient::on_portalInput_returnPressed()
{
    doConnect();
}

void GPClient::on_portalInput_editingFinished()
{
    populateGateways();
}

void GPClient::initSystemTrayIcon()
{
    systemTrayIcon = new QSystemTrayIcon(this);
    contextMenu = new QMenu("GlobalProtect", this);

    gatewaySwitchMenu = new QMenu("Switch Gateway", this);
    gatewaySwitchMenu->setIcon(QIcon::fromTheme("network-workgroup"));
    populateGateways();

    systemTrayIcon->setToolTip("GlobalProtect");
    systemTrayIcon->setContextMenu(contextMenu);

    connect(systemTrayIcon, &QSystemTrayIcon::activated, this, &GPClient::onSystemTrayActivated);
    connect(gatewaySwitchMenu, &QMenu::triggered, this, &GPClient::onGatewayChanged);

    openAction = contextMenu->addAction(QIcon::fromTheme("window-new"), "Open", this, &GPClient::activate);
    connectAction = contextMenu->addAction(QIcon::fromTheme("preferences-system-network"), "Connect", this, &GPClient::doConnect);
    contextMenu->addMenu(gatewaySwitchMenu);
    contextMenu->addSeparator();
    clearAction = contextMenu->addAction(QIcon::fromTheme("edit-clear"), "Reset", this, &GPClient::reset);
    quitAction = contextMenu->addAction(QIcon::fromTheme("application-exit"), "Quit", this, &GPClient::quit);

    systemTrayIcon->show();
}

void GPClient::initVpnStatus() {
    // If the Tunnel was already up when the client started, its real start time is
    // unknown, so the timer counts from now.
    updateConnectionStatus(stateFromVpn());
}

// The state matching the status the VPN service reports.
ConnectionState GPClient::stateFromVpn() const
{
    switch (vpn->status()) {
    case 1:
        return ConnectionState::Connecting;
    case 2:
        return ConnectionState::Connected;
    case 3:
        return ConnectionState::Disconnecting;
    case 4:
        // The Tunnel was lost and openconnect is retrying.
        return ConnectionState::Reconnecting;
    default:
        return ConnectionState::Disconnected;
    }
}

// Refills both Gateway pickers, the tray's Switch Gateway menu and the connected
// view's dropdown, from the same Gateways and current Gateway, so both always agree.
// Called whenever the Portal, its Gateways or the current Gateway change.
void GPClient::populateGateways()
{
    const QList<GPGateway> gateways = allGateways();
    const GPGateway current = currentGateway();
    populateGatewayMenu(gateways, current);
    populateGatewayInput(gateways, current);
}

void GPClient::populateGatewayMenu(const QList<GPGateway> &gateways, const GPGateway &current)
{
    LOGI << "Populating the Switch Gateway menu...";

    gatewaySwitchMenu->clear();

    if (gateways.isEmpty()) {
        gatewaySwitchMenu->addAction("<None>")->setData(QString());
        return;
    }

    // Each entry holds the Gateway name: an index would point into another Portal's
    // list if the Portal changed after the menu was filled.
    const QString currentGatewayName = current.name();
    for (const GPGateway &g : gateways) {
        QString iconImage = ":/images/radio_unselected.png";
        if (g.name() == currentGatewayName) {
            iconImage = ":/images/radio_selected.png";
        }
        gatewaySwitchMenu->addAction(QIcon(iconImage), QString("%1 (%2)").arg(g.name(), g.address()))->setData(g.name());
    }
}

// The connected view's Gateway dropdown; whether it is enabled also depends on the state.
void GPClient::populateGatewayInput(const QList<GPGateway> &gateways, const GPGateway &current)
{
    const GatewayChoice choice = presentGateways(gateways, current, state);

    const QSignalBlocker blocker(ui->gatewayInput);
    ui->gatewayInput->clear();
    for (int i = 0; i < choice.names.size(); ++i) {
        ui->gatewayInput->addItem(choice.names.at(i));
        ui->gatewayInput->setItemData(i, choice.addresses.at(i), Qt::ToolTipRole);
    }
    ui->gatewayInput->setCurrentIndex(choice.currentIndex);
    ui->gatewayInput->setEnabled(choice.enabled);
}

// The only place that sets the status text, the main button and the tray Connect action:
// it applies what the presenter returns for the state.
void GPClient::updateConnectionStatus(ConnectionState newState)
{
    state = newState;
    if (state == ConnectionState::Connected && !tunnelStartedAt.isValid()) {
        tunnelStartedAt = QDateTime::currentDateTime();
    } else if (state == ConnectionState::Disconnected || state == ConnectionState::Reconnecting) {
        // A lost Tunnel does not count as connected time: the timer restarts on recovery.
        tunnelStartedAt = QDateTime();
    }

    // The timer runs only while Connected, so a new Tunnel starts at 00:00:00.
    if (state == ConnectionState::Connected) {
        tunnelTimer->start();
    } else {
        tunnelTimer->stop();
    }

    const ConnectionView shown = presentConnection(state, tunnelSeconds());
    const bool idle = state == ConnectionState::Disconnected;

    showShield();
    ui->statusLabel->setText(shown.statusText);
    ui->connectButton->setText(shown.buttonText);
    ui->connectButton->setEnabled(shown.buttonEnabled);
    ui->portalInput->setReadOnly(!idle);
    ui->activeForLabel->setText(shown.activeForText);
    ui->connectedPortalValue->setText(portal());
    populateGatewayInput(allGateways(), currentGateway());
    showView(shown.visibleView);

    connectAction->setText(shown.buttonText);
    connectAction->setEnabled(shown.buttonEnabled);
    gatewaySwitchMenu->setEnabled(gatewayPickFor(state) != GatewayPick::Ignore);
    clearAction->setEnabled(idle);
    resetMenuAction->setEnabled(idle);
}

// The shield for the state, in the theme's colours, in the window and in the tray.
void GPClient::showShield()
{
    const Shield shield = presentConnection(state, tunnelSeconds()).shield;

    // Rendered at the highest pixel ratio of the screens, so the shield stays sharp on
    // HiDPI screens, also before the window is shown.
    const qreal ratio = qApp->devicePixelRatio();
    const QSize logicalSize(80, 80);
    QPixmap statusPixmap = QPixmap::fromImage(renderShield(shield, theme.shields, logicalSize * ratio));
    statusPixmap.setDevicePixelRatio(ratio);
    ui->statusImage->setAlignment(Qt::AlignCenter);
    ui->statusImage->setPixmap(statusPixmap);

    QIcon trayIcon;
    for (const int size : { 16, 22, 24, 32, 48, 64, 128, 256 }) {
        trayIcon.addPixmap(QPixmap::fromImage(renderShield(shield, theme.shields, QSize(size, size))));
    }
    systemTrayIcon->setIcon(trayIcon);
}

void GPClient::applyTheme(const Theme &newTheme)
{
    theme = newTheme;

    // The focus border follows the window text colour, like the rest of the window.
    const ButtonColours &b = theme.button;
    ui->connectButton->setStyleSheet(QString(
        "#connectButton {"
        "    background-color: %1;"
        "    color: %2;"
        "    border: 1px solid %1;"
        "    border-radius: 6px;"
        "    padding: 6px 12px;"
        "    font-weight: bold;"
        "}"
        "#connectButton:hover {"
        "    background-color: %3;"
        "    border-color: %3;"
        "}"
        "#connectButton:pressed {"
        "    background-color: %1;"
        "    border-color: %1;"
        "}"
        "#connectButton:focus {"
        "    border: 2px solid palette(window-text);"
        "}"
        "#connectButton:disabled {"
        "    background-color: %4;"
        "    border-color: %4;"
        "    color: %5;"
        "}")
        .arg(b.background.name(), b.text.name(), b.hoverBackground.name(), b.disabledBackground.name(), b.disabledText.name()));

    // Only the text colour is set on these labels; the rest follows the palette.
    QPalette secondary;
    secondary.setColor(QPalette::WindowText, theme.secondaryText);
    for (QLabel *label : { ui->portalLabel, ui->gatewayLabel, ui->connectedPortalLabel, ui->activeForLabel }) {
        label->setPalette(secondary);
    }

    showShield();
}

// Applies an in-progress state, except during a Gateway switch: "Switching Gateway..."
// lasts until the Tunnel is up on the new Gateway, through its login and connection.
void GPClient::updateUnlessSwitching(ConnectionState newState)
{
    updateConnectionStatus(state == ConnectionState::SwitchingGateway ? state : newState);
}

qint64 GPClient::tunnelSeconds() const
{
    return tunnelStartedAt.isValid() ? tunnelStartedAt.secsTo(QDateTime::currentDateTime()) : 0;
}

void GPClient::onTunnelTimerTick()
{
    ui->activeForLabel->setText(presentConnection(state, tunnelSeconds()).activeForText);
}

// Shows the page of the central area matching the view, and sizes the window to it:
// hidden pages get an Ignored size policy so the stack only measures the current one.
void GPClient::showView(VisibleView view)
{
    QWidget *const current = view == VisibleView::Connected ? ui->connectedView : ui->disconnectedView;
    for (int i = 0; i < ui->viewStack->count(); ++i) {
        QWidget *page = ui->viewStack->widget(i);
        const auto policy = page == current ? QSizePolicy::Preferred : QSizePolicy::Ignored;
        page->setSizePolicy(policy, policy);
    }
    ui->viewStack->setCurrentWidget(current);

    centralWidget()->layout()->activate();
    layout()->activate();
    setFixedHeight(sizeHint().height());
}

void GPClient::onSystemTrayActivated(QSystemTrayIcon::ActivationReason reason)
{
    switch (reason) {
        case QSystemTrayIcon::Trigger:
        case QSystemTrayIcon::DoubleClick:
            this->activate();
            break;
        default:
            break;
    }
}

void GPClient::onGatewayChanged(QAction *action)
{
    // The "<None>" entry holds no name: there is nothing to switch to.
    const QString name = action->data().toString();
    if (!name.isEmpty()) {
        switchGateway(name);
    }
}

// The dropdown items are the Gateway names (see presentGateways).
void GPClient::onGatewayInputActivated(int index)
{
    switchGateway(ui->gatewayInput->itemText(index));
}

// The one Gateway switch path, shared by the tray's Switch Gateway menu and the
// connected view's Gateway dropdown. The name is looked up in allGateways().
void GPClient::switchGateway(const QString &name)
{
    const GatewayPick pick = gatewayPickFor(state);
    if (pick == GatewayPick::Ignore) {
        LOGI << "Busy, ignoring the Gateway switch.";
        return;
    }

    const std::optional<GPGateway> found = findGateway(allGateways(), name);
    if (!found) {
        LOGW << "The Portal " << portal() << " has no Gateway " << name << ", ignoring the Gateway switch.";
        return;
    }

    const GPGateway g = *found;

    // If the selected gateway is the same as the current gateway
    if (g.name() == currentGateway().name()) {
        return;
    }

    gatewayBeforeSwitch = currentGateway();
    setCurrentGateway(g);

    if (pick == GatewayPick::Switch) {
        // The switch is the user's, even after a reconnect that ended in this Tunnel.
        connectStart = ConnectStart::User;
        rejectedCookieGateway.clear();
        updateConnectionStatus(ConnectionState::SwitchingGateway);
        vpn->disconnect();
        switchWaits = 0;
        switchTimeout->start();
    }
}

void GPClient::doConnect()
{
    connectOrDisconnect(ConnectStart::User);
}

void GPClient::connectOrDisconnect(ConnectStart start)
{
    LOGI << "Start connecting...";

    const auto portal = this->portal();

    // Display the main window if portal is empty
    if (portal.isEmpty()) {
        activate();
        return;
    }

    if (state == ConnectionState::Disconnected) {
        connectStart = start;
        rejectedCookieGateway.clear();
        settings::save("portal", portal);

        // Login to the previously saved gateway
        if (!currentGateway().name().isEmpty()) {
            LOGI << "Start gateway login using the previously saved gateway...";
            isQuickConnect = true;
            gatewayLogin();
        } else {
            // Perform the portal login
            LOGI << "Start portal login...";
            portalLogin();
        }
    } else if (state == ConnectionState::Connected || state == ConnectionState::Reconnecting) {
        LOGI << "Start disconnecting the VPN...";

        updateConnectionStatus(ConnectionState::Disconnecting);
        vpn->disconnect();
    } else {
        // A login, connection or disconnection is already in progress.
        LOGI << "Busy, ignoring the request.";
    }
}

// Login to the portal interface to get the portal config and preferred gateway
void GPClient::portalLogin()
{
    auto *portalAuth = new PortalAuthenticator(portal(), clientos());

    connect(portalAuth, &PortalAuthenticator::success, [this, portalAuth](const PortalConfigResponse response, const QString region) {
        this->onPortalSuccess(response, region);
        portalAuth->deleteLater();
    });
    // Prelogin failed on the portal interface, try to treat the portal as a gateway interface
    connect(portalAuth, &PortalAuthenticator::preloginFailed, [this, portalAuth](const QString msg) {
        this->onPortalPreloginFail(msg);
        portalAuth->deleteLater();
    });
    connect(portalAuth, &PortalAuthenticator::portalConfigFailed, [this, portalAuth](const QString msg) {
        this->onPortalConfigFail(msg);
        portalAuth->deleteLater();
    });
    // Portal login failed
    connect(portalAuth, &PortalAuthenticator::fail, [this, portalAuth](const QString &msg) {
        this->onPortalFail(msg);
        portalAuth->deleteLater();
    });

    updateUnlessSwitching(ConnectionState::Authenticating);
    portalAuth->authenticate();
}

void GPClient::onPortalSuccess(const PortalConfigResponse portalConfig, const QString region)
{
    LOGI << "Portal authentication succeeded.";

    // No gateway found in portal configuration
    if (portalConfig.allGateways().size() == 0) {
        LOGI << "No gateway found in portal configuration, treat the portal address as a gateway.";
        tryGatewayLogin();
        return;
    }

    GPGateway gateway = filterPreferredGateway(portalConfig.allGateways(), region);
    // A Portal login run for a Gateway switch ends on the Gateway the user picked.
    if (state == ConnectionState::SwitchingGateway) {
        const QString picked = currentGateway().name();
        gateway = switchTargetAfterPortalLogin(portalConfig.allGateways(), picked, gateway);
        if (gateway.name() != picked) {
            LOGW << "The Portal Config no longer lists the Gateway " << picked << ", switching to the preferred Gateway " << gateway.name() << " instead.";
        }
    }
    setAllGateways(portalConfig.allGateways());
    setCurrentGateway(gateway);
    this->portalConfig = portalConfig;

    gatewayLogin();
}

void GPClient::onPortalPreloginFail(const QString msg)
{
    // During a Gateway switch the Portal is known to work as a Portal: a failure ends the switch.
    if (state == ConnectionState::SwitchingGateway) {
        LOGW << "Portal prelogin failed during the Gateway switch. " << msg;
        onPortalFail(msg);
        return;
    }
    LOGI << "Portal prelogin failed, treat the portal address as a gateway." << msg;
    tryGatewayLogin();
}

void GPClient::onPortalConfigFail(const QString msg)
{
    if (state == ConnectionState::SwitchingGateway) {
        LOGW << "Failed to get the Portal Config during the Gateway switch. " << msg;
        onPortalFail(msg);
        return;
    }
    LOGI << "Failed to get the portal configuration, " << msg << " Treat the portal address as gateway.";
    tryGatewayLogin();
}

void GPClient::onPortalFail(const QString &msg)
{
    if (!msg.isEmpty()) {
        openMessageBox("Portal authentication failed.", msg);
    }

    updateConnectionStatus(ConnectionState::Disconnected);
}

void GPClient::tryGatewayLogin()
{
    LOGI << "Try to perform login on the the gateway interface...";

    // Treat the portal input as the gateway address
    GPGateway g;
    g.setName(portal());
    g.setAddress(portal());

    QList<GPGateway> gateways;
    gateways.append(g);

    setAllGateways(gateways);
    setCurrentGateway(g);

    gatewayLogin();
}

// Opens the Tunnel to the current Gateway with its saved cookie, or logs in to it.
void GPClient::gatewayLogin()
{
    if (!openTunnelWithSavedCookie()) {
        logInToGateway();
    }
}

// The login of a Gateway switch: none with a cookie saved for the new Gateway, else
// the Portal login first when no Portal Auth Cookie is held.
void GPClient::switchLogin()
{
    if (openTunnelWithSavedCookie()) {
        return;
    }
    if (switchLoginFor(portalConfig.userAuthCookie()) == SwitchLogin::PortalThenGateway) {
        LOGI << "No Portal Auth Cookie held for the Gateway switch, logging in to the Portal first...";
        portalLogin();
    } else {
        logInToGateway();
    }
}

// Opens the Tunnel with the Gateway Auth Cookie saved for the current Gateway, unless
// there is none or the Gateway rejected it during this Connect. False if the Connect
// has to log in instead.
bool GPClient::openTunnelWithSavedCookie()
{
    const QString address = currentGateway().address();
    if (address.isEmpty()) {
        return false;  // logInToGateway reports it
    }

    // Before the keychain read, which runs a nested event loop (and can wait on the
    // keychain unlock): a second click on Connect meanwhile is ignored as busy.
    updateUnlessSwitching(ConnectionState::Authenticating);

    QString saved;
    settings::secureGet(savedCookieKey(address), saved);
    if (gatewayAuthFor(saved, address == rejectedCookieGateway) == GatewayAuth::LogIn) {
        return false;
    }

    LOGI << "Opening the Tunnel to the Gateway " << address << " with its saved Gateway Auth Cookie " << redact(saved);
    openTunnel(saved, true);
    return true;
}

// Logs in to the current Gateway for a fresh Gateway Auth Cookie.
void GPClient::logInToGateway()
{
    LOGI << "Performing gateway login...";

    if (currentGateway().address().isEmpty()) {
        LOGE << "No gateway selected (selected: " << settings::get(portal() + "_selectedGateway").toString() << "), cannot login.";
        onGatewayFail("No gateway selected, please reconnect to the portal.");
        return;
    }

    GatewayAuthenticatorParams params = GatewayAuthenticatorParams::fromPortalConfigResponse(portalConfig);
    params.setClientos(clientos());

    GatewayAuthenticator *gatewayAuth;
    gatewayAuth = new GatewayAuthenticator(currentGateway().address(), params);

    connect(gatewayAuth, &GatewayAuthenticator::success, [this, gatewayAuth](const QString &authToken) {
        this->onGatewaySuccess(authToken);
        gatewayAuth->deleteLater();
    });
    connect(gatewayAuth, &GatewayAuthenticator::fail, [this, gatewayAuth](const QString &msg) {
        this->onGatewayFail(msg);
        gatewayAuth->deleteLater();
    });

    updateUnlessSwitching(ConnectionState::Authenticating);
    gatewayAuth->authenticate();
}

void GPClient::onGatewaySuccess(const QString &authCookie)
{
    LOGI << "Gateway login succeeded, got the cookie " << redact(authCookie);

    isQuickConnect = false;

    const QString address = currentGateway().address();
    if (!settings::secureSave(savedCookieKey(address), authCookie)) {
        LOGW << "Could not save the Gateway Auth Cookie of the Gateway " << address << " in the keychain, the next Connect logs in again.";
    }

    openTunnel(authCookie, false);
}

// Asks the service to open the Tunnel to the current Gateway with the cookie, saved
// or fresh from a login.
void GPClient::openTunnel(const QString &authCookie, bool savedCookie)
{
    // connectStart stays until the Tunnel is up: the login after a rejected saved
    // cookie still belongs to the reconnect that started the Connect.
    if (!connectCallsService(connectStart, serviceHasOwner)) {
        LOGW << "GPService stopped during the login of the reconnect after its restart, not connecting the Tunnel.";
        updateConnectionStatus(ConnectionState::Disconnected);
        return;
    }

    QList<QString> gatewayAddresses;
    for (GPGateway &gw : allGateways()) {
      gatewayAddresses.push_back(gw.address());
    }
    const QString address = currentGateway().address();
    tunnelRun = TunnelRun { .gatewayAddress = address, .savedCookie = savedCookie };
    vpn->connect(address, gatewayAddresses, portalConfig.username(), authCookie);
    updateUnlessSwitching(ConnectionState::Connecting);
}

void GPClient::onGatewayFail(const QString &msg)
{
    // If the quick connect on gateway failed, perform the portal login
    if (isQuickConnect && !msg.isEmpty()) {
        isQuickConnect = false;
        LOGI << "Quick connection failed, trying to portal login...";
        portalLogin();
        return;
    }

    if (!msg.isEmpty()) {
        openMessageBox("Gateway authentication failed.", msg);
    }

    updateConnectionStatus(ConnectionState::Disconnected);
}

void GPClient::activate()
{
    activateWindow();
    showNormal();
}

QString GPClient::portal() const
{
    const QString input = ui->portalInput->text().trimmed();

    if (input.startsWith("http")) {
        return QUrl(input).authority();
    }
    return input;
}

// The Gateway pickers list the Gateways saved for the Portal, so they follow it.
void GPClient::portal(QString p)
{
    ui->portalInput->setText(p);
    populateGateways();
}

// The Gateways saved for the current Portal only: from its Portal Config, or the
// Portal itself when it was used directly as a Gateway.
QList<GPGateway> GPClient::allGateways() const
{
    return GPGateway::fromJson(settings::get(portal() + "_gateways").toString());
}

void GPClient::setAllGateways(QList<GPGateway> gateways)
{
    LOGI << "Updating all the gateways...";

    settings::save(portal() + "_gateways", GPGateway::serialize(gateways));
    populateGateways();
}

GPGateway GPClient::currentGateway() const
{
    const QString selectedGateway = settings::get(portal() + "_selectedGateway").toString();

    for (auto g : allGateways()) {
        if (g.name() == selectedGateway) {
            return g;
        }
    }
    return GPGateway{};
}

void GPClient::setCurrentGateway(const GPGateway gateway)
{
    LOGI << "Updating the current gateway to " << gateway.name();

    // Do not overwrite the portal input with the gateway address: the saved gateways
    // and the selected gateway are keyed by the portal address.
    settings::save(portal() + "_selectedGateway", gateway.name());
    populateGateways();
}

void GPClient::reset()
{
    settings::clear();
    populateGateways();
    ui->portalInput->clear();
}

void GPClient::quit()
{
    // Neither a drop watched before nor the Tunnel going down now is reconnected
    // (see watchTunnelDrop).
    tunnelDrop = {};
    quitting = true;
    vpn->disconnect();
    QApplication::quit();
}

void GPClient::onVPNConnected()
{
    // The Connect is over: a later Gateway login failure is not a quick connect's.
    isQuickConnect = false;
    connectStart = ConnectStart::User;  // a later login (a Gateway switch) is the user's
    tunnelRun.cameUp = true;
    updateConnectionStatus(ConnectionState::Connected);
}

void GPClient::onVPNDisconnected()
{
    switchTimeout->stop();
    tunnelDrop = watchTunnelDrop(state, quitting, clock.elapsed());

    const TunnelRun run = std::exchange(tunnelRun, TunnelRun{});
    const AfterTunnelEnd afterEnd = afterTunnelEnded(run, quitting);
    if (afterEnd != AfterTunnelEnd::KeepCookie) {
        LOGI << "The Gateway " << run.gatewayAddress << " rejected the Gateway Auth Cookie, deleting it.";
        if (!settings::secureDelete(savedCookieKey(run.gatewayAddress))) {
            LOGW << "Could not delete the Gateway Auth Cookie of the Gateway " << run.gatewayAddress << " from the keychain.";
        }
    }

    // During a Gateway switch the old Tunnel (the one with a start time) went down:
    // open the Tunnel to the new Gateway and stay in SwitchingGateway until it is up.
    // If the new Tunnel goes down before it came up, the switch ends as a disconnect.
    if (state == ConnectionState::SwitchingGateway && tunnelStartedAt.isValid()) {
        tunnelStartedAt = QDateTime();
        switchLogin();
        return;
    }

    // The saved cookie never opened the Tunnel: the Connect goes on into the login,
    // with no error dialog. It logs in this time (see gatewayAuthFor).
    if (afterEnd == AfterTunnelEnd::DeleteCookieAndLogIn) {
        rejectedCookieGateway = run.gatewayAddress;
        LOGI << "The saved Gateway Auth Cookie was rejected, logging in to the Gateway " << currentGateway().name() << "...";
        if (state == ConnectionState::SwitchingGateway) {
            switchLogin();
        } else {
            gatewayLogin();
        }
        return;
    }

    updateConnectionStatus(ConnectionState::Disconnected);
}

// The Tunnel was lost and openconnect is retrying. It ends in connected() when the
// Tunnel recovers, or in disconnected() when openconnect gives up and exits.
void GPClient::onVPNReconnecting()
{
    updateUnlessSwitching(ConnectionState::Reconnecting);
}

// The old Tunnel never reported going down during a Gateway switch: show what the
// VPN service reports instead of "Switching Gateway..." forever. A Tunnel still up runs
// on the previous Gateway, so that one becomes current again. A Tunnel still closing
// will go down, so the switch waits for it.
void GPClient::onSwitchTimeout()
{
    if (state == ConnectionState::SwitchingGateway && tunnelStartedAt.isValid()) {
        LOGW << "The Tunnel did not go down for the Gateway switch, reading the VPN status again.";
        const ConnectionState vpnState = stateFromVpn();
        if (switchTimeoutKeepsWaiting(vpnState, switchWaits)) {
            LOGW << "The Tunnel is still closing, waiting for it before switching Gateway.";
            ++switchWaits;
            switchTimeout->start();
            return;
        }
        updateConnectionStatus(vpnState);
        if (switchTimeoutRestoresPreviousGateway(state)) {
            LOGW << "The Tunnel is still on the Gateway " << gatewayBeforeSwitch.name() << ", restoring it as the current Gateway.";
            setCurrentGateway(gatewayBeforeSwitch);
        }
    }
}

void GPClient::onVPNError(QString errorMessage)
{
    updateConnectionStatus(ConnectionState::Disconnected);
    openMessageBox("Failed to connect", errorMessage);
}

// The service relays openconnect's output line by line; a rejected cookie is acted on
// once openconnect has exited (onVPNDisconnected).
void GPClient::onVPNLogAvailable(QString log)
{
    LOGI << log;
    if (isCookieRejection(log)) {
        tunnelRun.cookieRejected = true;
    }
}

void GPClient::onServiceOwnerLost()
{
    serviceHasOwner = false;
    tunnelDrop = afterServiceOwnerLost(tunnelDrop);
}

// The reconnect starts only here, once the new service owns the name: the service is
// DBus-activatable, so a call while the name has no owner (system shutdown, a stopped
// service) would start it again. openTunnel checks the owner again after the login.
void GPClient::onServiceOwnerGained()
{
    serviceHasOwner = true;
    const bool reconnect = reconnectsAfterServiceRestart(tunnelDrop, state, clock.elapsed());
    tunnelDrop = {};  // one restart gets at most one reconnect
    if (reconnect) {
        LOGI << "GPService restarted while the Tunnel was up, reconnecting the Tunnel to the Gateway " << currentGateway().name() << "...";
        connectOrDisconnect(ConnectStart::ReconnectAfterRestart);
    }
}
