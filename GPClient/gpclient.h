#ifndef GPCLIENT_H
#define GPCLIENT_H

#include <optional>

#include <QtCore/QDateTime>
#include <QtCore/QElapsedTimer>
#include <QtCore/QTimer>
#include <QtDBus/QDBusServiceWatcher>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QSystemTrayIcon>
#include <QtWidgets/QMenu>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QPushButton>

#include "connectionview.h"
#include "dropreconnect.h"
#include "portalconfigresponse.h"
#include "savedcookie.h"
#include "servicerestart.h"
#include "signout.h"
#include "settingsdialog.h"
#include "vpn.h"
#include "gatewayauthenticator.h"

QT_BEGIN_NAMESPACE
namespace Ui { class GPClient; }
QT_END_NAMESPACE

class GPClient : public QMainWindow
{
    Q_OBJECT

public:
    GPClient(QWidget *parent, IVpn *vpn, const Theme &theme);

    // Colours what the application palette does not cover: the shield in the window
    // and the tray, the main button and the secondary labels.
    void applyTheme(const Theme &theme);

    void activate();
    void quit();

    QString portal() const;
    void portal(QString);

    GPGateway currentGateway() const;
    void setCurrentGateway(const GPGateway gateway);

    void doConnect();
    void signOut();
    void reset();

protected:
    void changeEvent(QEvent *event) override;

private slots:
    void openSettings();
    void showAbout();
    void onSettingsAccepted();

    void on_connectButton_clicked();
    void on_portalInput_returnPressed();
    void on_portalInput_editingFinished();

    void onSystemTrayActivated(QSystemTrayIcon::ActivationReason reason);
    void onGatewayChanged(QAction *action);
    void onGatewayInputActivated(int index);
    void onTunnelTimerTick();
    void onSwitchTimeout();

    void onPortalSuccess(const PortalConfigResponse portalConfig, const QString region);
    void onPortalPreloginFail(const QString msg);
    void onPortalConfigFail(const QString msg);
    void onPortalFail(const QString &msg);

    void onGatewaySuccess(const QString &authCookie);
    void onGatewayFail(const QString &msg);

    void onVPNConnected();
    void onVPNDisconnected();
    void onVPNReconnecting();
    void onVPNError(QString errorMessage);
    void onVPNLogAvailable(QString log);

    void onServiceOwnerLost();
    void onServiceOwnerGained();

    void onDropReconnectTimeout();
    void onLoginPrompted();

private:
    Ui::GPClient *ui;
    IVpn *vpn;

    QSystemTrayIcon *systemTrayIcon;
    QMenu *contextMenu;
    QAction *openAction;
    QAction *connectAction;

    QMenu *gatewaySwitchMenu;
    QAction *signOutAction;
    QAction *clearAction;
    QAction *quitAction;

    SettingsDialog *settingsDialog;
    QToolButton *actionsButton { nullptr };
    QMenu *actionsMenu;
    QAction *signOutMenuAction;
    QAction *resetMenuAction;

    Theme theme;
    ConnectionState state { ConnectionState::Disconnected };    // When the current Tunnel came up; invalid while no Tunnel is up (including the
    // part of a Gateway switch after the old Tunnel went down).
    QDateTime tunnelStartedAt;
    QTimer *tunnelTimer;  // refreshes the "Active for" text once per second while Connected
    QTimer *switchTimeout;  // ends a Gateway switch whose old Tunnel never reports going down
    int switchWaits { 0 };  // how often switchTimeout restarted for an old Tunnel still closing
    GPGateway gatewayBeforeSwitch;  // the Gateway of the old Tunnel during a Gateway switch

    // Watches the GPService name on the system bus, so a Tunnel dropped by a service
    // restart is reconnected once the new service is up (see servicerestart.h).
    QDBusServiceWatcher *serviceWatcher;
    QElapsedTimer clock;  // monotonic time for tunnelDrop
    TunnelDrop tunnelDrop;
    bool quitting { false };  // Quit was chosen: the Tunnel going down is not reconnected
    bool serviceHasOwner { false };  // the GPService name has an owner on the system bus
    ConnectStart connectStart { ConnectStart::User };  // who started the current Connect flow

    // The reconnect after openconnect exited on its own while the Tunnel was up (see
    // dropreconnect.h). The timer runs while the window waits for the next attempt.
    QTimer *dropReconnectTimer;
    DropReconnect dropReconnect;

    bool isQuickConnect { false };
    PortalConfigResponse portalConfig;

    TunnelRun tunnelRun;              // the openconnect process of the current Tunnel
    QString rejectedCookieGateway;    // the Gateway that rejected its saved cookie during this Connect

    // A Sign Out asked for during a Disconnect: it posts logout.esp to these Gateways
    // once openconnect exited (see SignOutStep::WaitForTunnelEnd).
    std::optional<QStringList> signOutAfterTunnelEnd;
    // A Sign Out asked for during a Connect: it runs at the first state that is not a
    // Connect's (see SignOutStep::WaitForConnectEnd).
    bool signOutAfterConnect { false };

    void setupSettings();
    void setupActionsMenu();
    void updateActionsIcon();

    void initSystemTrayIcon();
    void initVpnStatus();
    ConnectionState stateFromVpn() const;
    void populateGateways();
    void populateGatewayMenu(const QList<GPGateway> &gateways, const GPGateway &current);
    void populateGatewayInput(const QList<GPGateway> &gateways, const GPGateway &current);
    void updateConnectionStatus(ConnectionState newState);
    void updateUnlessSwitching(ConnectionState newState);
    void showShield();
    qint64 tunnelSeconds() const;
    void switchGateway(const QString &name);
    void connectOrDisconnect(ConnectStart start);
    void startConnect(ConnectStart start);
    bool waitForNextAttempt();
    void stopDropReconnect();
    void showConnectError(const QString &message, const QString &details);
    void showView(VisibleView view);

    void portalLogin();
    void tryGatewayLogin();
    void gatewayLogin();
    void logInToGateway();
    void switchLogin();
    bool openTunnelWithSavedCookie();
    void openTunnel(const QString &authCookie, bool savedCookie);

    void recordCookieGatewaysOnce();
    QStringList cookieGateways() const;
    void rememberCookieGateway(const QString &address);
    void forgetCookieGateways(const QStringList &addresses);
    void updateSignOutActions();
    void runSignOutStep(SignOutStep step, const QStringList &gateways);
    void signOutNowIfWaiting();

    QList<GPGateway> allGateways() const;
    void setAllGateways(QList<GPGateway> gateways);
};
#endif // GPCLIENT_H
