// Tests for the reconnect after a gpservice restart: which Tunnel drops are
// followed by a reconnect when the service name gets a new owner.

#include <QtTest/QTest>

#include "servicerestart.h"

Q_DECLARE_METATYPE(ConnectionState)

namespace {

// The drop at 10 s, the old owner gone 50 ms later, as journal entries of a restart show.
const qint64 droppedAt = 10000;
const bool quitting = true;
const bool notQuitting = false;

TunnelDrop restartDrop(ConnectionState stateAtDrop)
{
    return afterServiceOwnerLost(watchTunnelDrop(stateAtDrop, notQuitting, droppedAt));
}

} // namespace

class TestServiceRestart : public QObject
{
    Q_OBJECT

private slots:
    void reconnectsWhenServiceRestartsUnderTheTunnel_data()
    {
        QTest::addColumn<ConnectionState>("stateAtDrop");

        QTest::newRow("Connected") << ConnectionState::Connected;
        QTest::newRow("Reconnecting") << ConnectionState::Reconnecting;
    }

    void reconnectsWhenServiceRestartsUnderTheTunnel()
    {
        QFETCH(ConnectionState, stateAtDrop);

        QVERIFY(reconnectsAfterServiceRestart(restartDrop(stateAtDrop), ConnectionState::Disconnected, droppedAt + 500));
    }

    // A Disconnect click leaves the window on Disconnecting before the service is
    // asked to disconnect, a Gateway switch on Switching Gateway.
    void noReconnectWhenTheDropWasNotAnUpTunnelLost_data()
    {
        QTest::addColumn<ConnectionState>("stateAtDrop");

        QTest::newRow("Disconnect click") << ConnectionState::Disconnecting;
        QTest::newRow("Gateway switch") << ConnectionState::SwitchingGateway;
        QTest::newRow("Tunnel not up yet") << ConnectionState::Connecting;
        QTest::newRow("no Tunnel") << ConnectionState::Disconnected;
    }

    void noReconnectWhenTheDropWasNotAnUpTunnelLost()
    {
        QFETCH(ConnectionState, stateAtDrop);

        QVERIFY(!reconnectsAfterServiceRestart(restartDrop(stateAtDrop), ConnectionState::Disconnected, droppedAt + 500));
    }

    // Quit leaves the window as it is: the Tunnel was still up when it went down.
    void noReconnectAfterQuit_data()
    {
        reconnectsWhenServiceRestartsUnderTheTunnel_data();
    }

    void noReconnectAfterQuit()
    {
        QFETCH(ConnectionState, stateAtDrop);
        const TunnelDrop drop = afterServiceOwnerLost(watchTunnelDrop(stateAtDrop, quitting, droppedAt));

        QVERIFY(!reconnectsAfterServiceRestart(drop, ConnectionState::Disconnected, droppedAt + 500));
    }

    void reconnectsWhenTheNewOwnerComesAtTheTimeLimit()
    {
        QVERIFY(reconnectsAfterServiceRestart(restartDrop(ConnectionState::Connected), ConnectionState::Disconnected, droppedAt + 5000));
    }

    // A service stopped for good gets its next owner much later, if ever (a later
    // DBus activation or boot): that is not a restart under the Tunnel.
    void noReconnectWhenTheNewOwnerComesAfterTheTimeLimit()
    {
        QVERIFY(!reconnectsAfterServiceRestart(restartDrop(ConnectionState::Connected), ConnectionState::Disconnected, droppedAt + 5001));
        QVERIFY(!reconnectsAfterServiceRestart(restartDrop(ConnectionState::Connected), ConnectionState::Disconnected, droppedAt + 600000));
    }

    // openconnect exited on its own (Gateway logout, crash) while the service kept
    // running: the name never lost its owner, so a later owner change is not this drop's.
    void noReconnectWhenTheServiceKeptItsOwner()
    {
        const TunnelDrop drop = watchTunnelDrop(ConnectionState::Connected, notQuitting, droppedAt);

        QVERIFY(!reconnectsAfterServiceRestart(drop, ConnectionState::Disconnected, droppedAt + 500));
    }

    // The user clicked Connect before the new owner came: that login is the reconnect.
    void noReconnectWhenTheUserAlreadyStartedAConnection_data()
    {
        QTest::addColumn<ConnectionState>("stateNow");

        QTest::newRow("Authenticating") << ConnectionState::Authenticating;
        QTest::newRow("Connecting") << ConnectionState::Connecting;
        QTest::newRow("Connected") << ConnectionState::Connected;
    }

    void noReconnectWhenTheUserAlreadyStartedAConnection()
    {
        QFETCH(ConnectionState, stateNow);

        QVERIFY(!reconnectsAfterServiceRestart(restartDrop(ConnectionState::Connected), stateNow, droppedAt + 500));
    }

    // The reconnect failed and the service restarts again: GPClient forgot the drop
    // when the new owner came, and a forgotten drop gets no reconnect.
    void reconnectsOncePerRestart()
    {
        const TunnelDrop forgotten {};
        const TunnelDrop lostAgain = afterServiceOwnerLost(forgotten);

        QVERIFY(!reconnectsAfterServiceRestart(forgotten, ConnectionState::Disconnected, droppedAt + 1000));
        QVERIFY(!reconnectsAfterServiceRestart(lostAgain, ConnectionState::Disconnected, droppedAt + 1000));
    }

    // The reconnect's login can take minutes (SAML): if the service was stopped
    // meanwhile, calling it would start it again by DBus activation.
    void reconnectCallsTheServiceOnlyWhileItsNameHasAnOwner()
    {
        QVERIFY(connectCallsService(ConnectStart::ReconnectAfterRestart, true));
        QVERIFY(!connectCallsService(ConnectStart::ReconnectAfterRestart, false));
    }

    // Same for the reconnect after openconnect exited (dropreconnect.h).
    void reconnectAfterADropCallsTheServiceOnlyWhileItsNameHasAnOwner()
    {
        QVERIFY(connectCallsService(ConnectStart::ReconnectAfterDrop, true));
        QVERIFY(!connectCallsService(ConnectStart::ReconnectAfterDrop, false));
    }

    // A Connect the user asked for may start the service, as before.
    void userConnectCallsTheServiceWithOrWithoutAnOwner()
    {
        QVERIFY(connectCallsService(ConnectStart::User, true));
        QVERIFY(connectCallsService(ConnectStart::User, false));
    }
};

QTEST_APPLESS_MAIN(TestServiceRestart)
#include "tst_servicerestart.moc"
