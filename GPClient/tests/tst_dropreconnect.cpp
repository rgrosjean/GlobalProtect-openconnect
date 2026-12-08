// Tests for the reconnect after openconnect exits on its own while the Tunnel was
// up: which drops get it, when its attempts run, and when they stop.

#include <QtTest/QTest>

#include "dropreconnect.h"

Q_DECLARE_METATYPE(ConnectionState)
Q_DECLARE_METATYPE(ConnectStart)

namespace {

const qint64 droppedAt = 10000;
const qint64 firstAttemptAt = droppedAt + 5000;
const bool quitting = true;
const bool notQuitting = false;

DropReconnect upTunnelDrop()
{
    return reconnectAfterDrop({}, ConnectionState::Connected, notQuitting, droppedAt);
}

} // namespace

class TestDropReconnect : public QObject
{
    Q_OBJECT

private slots:
    void reconnectsWhenOpenconnectExitsWhileTheTunnelIsUp_data()
    {
        QTest::addColumn<ConnectionState>("stateAtDrop");

        QTest::newRow("Connected") << ConnectionState::Connected;
        QTest::newRow("Reconnecting") << ConnectionState::Reconnecting;
    }

    void reconnectsWhenOpenconnectExitsWhileTheTunnelIsUp()
    {
        QFETCH(ConnectionState, stateAtDrop);
        const DropReconnect drop = reconnectAfterDrop({}, stateAtDrop, notQuitting, droppedAt);

        QCOMPARE(nextAttemptAtMs(drop), std::optional<qint64>(droppedAt + 5000));
    }

    // A Disconnect click leaves the window on Disconnecting before the service is
    // asked to disconnect, a Gateway switch on Switching Gateway.
    void noReconnectWhenTheUserTookTheTunnelDown_data()
    {
        QTest::addColumn<ConnectionState>("stateAtDrop");

        QTest::newRow("Disconnect click") << ConnectionState::Disconnecting;
        QTest::newRow("Gateway switch") << ConnectionState::SwitchingGateway;
        QTest::newRow("Tunnel not up yet") << ConnectionState::Connecting;
        QTest::newRow("no Tunnel") << ConnectionState::Disconnected;
    }

    void noReconnectWhenTheUserTookTheTunnelDown()
    {
        QFETCH(ConnectionState, stateAtDrop);

        QCOMPARE(nextAttemptAtMs(reconnectAfterDrop({}, stateAtDrop, notQuitting, droppedAt)), std::nullopt);
    }

    void noReconnectAfterQuit()
    {
        QCOMPARE(nextAttemptAtMs(reconnectAfterDrop({}, ConnectionState::Connected, quitting, droppedAt)), std::nullopt);
    }

    // The openconnect of an attempt exiting is that attempt failing, not a new drop:
    // the attempts go on from where they were and never start over.
    void disconnectedDuringTheAttemptsIsNotANewDrop_data()
    {
        QTest::addColumn<ConnectionState>("stateAtDrop");

        QTest::newRow("attempt connecting") << ConnectionState::Connecting;
        QTest::newRow("attempt pending") << ConnectionState::Reconnecting;
    }

    void disconnectedDuringTheAttemptsIsNotANewDrop()
    {
        QFETCH(ConnectionState, stateAtDrop);
        const DropReconnect second = afterAttemptStarted(afterAttemptStarted(upTunnelDrop()));

        const DropReconnect after = reconnectAfterDrop(second, stateAtDrop, notQuitting, droppedAt + 40000);

        QCOMPARE(nextAttemptAtMs(after), std::optional<qint64>(droppedAt + 120000));
    }

    // The Tunnel came back and went down again: that drop gets attempts of its own.
    void aLaterDropGetsAttemptsOfItsOwn()
    {
        const DropReconnect later = reconnectAfterDrop({}, ConnectionState::Connected, notQuitting, droppedAt + 600000);

        QCOMPARE(nextAttemptAtMs(later), std::optional<qint64>(droppedAt + 605000));
    }

    // About 5 s, 30 s and 2 min after the drop, then no more.
    void attemptsRunOnTheScheduleThenStop()
    {
        DropReconnect drop = upTunnelDrop();

        QCOMPARE(nextAttemptAtMs(drop), std::optional<qint64>(droppedAt + 5000));
        drop = afterAttemptStarted(drop);
        QCOMPARE(nextAttemptAtMs(drop), std::optional<qint64>(droppedAt + 30000));
        drop = afterAttemptStarted(drop);
        QCOMPARE(nextAttemptAtMs(drop), std::optional<qint64>(droppedAt + 120000));
        drop = afterAttemptStarted(drop);
        QCOMPARE(nextAttemptAtMs(drop), std::nullopt);
    }

    // Between attempts the window shows Reconnecting (in-progress shield, Disconnect
    // enabled); after the last failed one, Not Connected.
    void windowWaitsOnReconnectingBetweenAttempts()
    {
        DropReconnect drop = upTunnelDrop();
        QCOMPARE(stateWithoutTunnel(drop), ConnectionState::Reconnecting);
        drop = afterAttemptStarted(afterAttemptStarted(drop));
        QCOMPARE(stateWithoutTunnel(drop), ConnectionState::Reconnecting);
        drop = afterAttemptStarted(drop);
        QCOMPARE(stateWithoutTunnel(drop), ConnectionState::Disconnected);
        QCOMPARE(stateWithoutTunnel({}), ConnectionState::Disconnected);
    }

    // The attempt numbers for the log line.
    void attemptsAreNumberedFromOne()
    {
        DropReconnect drop = afterAttemptStarted(upTunnelDrop());
        QCOMPARE(drop.attemptsStarted, 1);
        drop = afterAttemptStarted(afterAttemptStarted(drop));
        QCOMPARE(drop.attemptsStarted, 3);
    }

    // The user should not get a login window every few minutes while away: the
    // attempt that showed one is the last, whichever it was.
    void noFurtherAttemptOnceALoginPromptWasShown()
    {
        const DropReconnect first = afterAttemptStarted(upTunnelDrop());

        QCOMPARE(nextAttemptAtMs(afterLoginPrompted(first)), std::nullopt);
        QCOMPARE(stateWithoutTunnel(afterLoginPrompted(first)), ConnectionState::Disconnected);
        QVERIFY(!attemptRuns(afterLoginPrompted(upTunnelDrop()), ConnectionState::Reconnecting, true, firstAttemptAt));
    }

    void attemptRunsWhileTheWindowWaitsForIt()
    {
        QVERIFY(attemptRuns(upTunnelDrop(), ConnectionState::Reconnecting, true, firstAttemptAt));
        QVERIFY(attemptRuns(afterAttemptStarted(upTunnelDrop()), ConnectionState::Reconnecting, true, droppedAt + 30000));
    }

    // The service is DBus-activatable: a call while its name has no owner starts it again.
    void noAttemptWhileTheServiceNameHasNoOwner()
    {
        QVERIFY(!attemptRuns(upTunnelDrop(), ConnectionState::Reconnecting, false, firstAttemptAt));
    }

    // Until the restart time limit has passed, the drop may still be a service restart,
    // which the reconnect after a restart handles (servicerestart.h): an attempt then
    // would reconnect the same drop twice. A timer firing early does not run it.
    void noAttemptBeforeTheServiceRestartTimeLimit()
    {
        QVERIFY(!attemptRuns(upTunnelDrop(), ConnectionState::Reconnecting, true, droppedAt + serviceRestartTimeLimitMs - 1));
        QVERIFY(attemptRuns(upTunnelDrop(), ConnectionState::Reconnecting, true, droppedAt + serviceRestartTimeLimitMs));
    }

    // The user started something else meanwhile (Sign Out leaves Not Connected).
    void noAttemptOnceTheWindowLeftReconnecting_data()
    {
        QTest::addColumn<ConnectionState>("stateNow");

        QTest::newRow("Disconnected") << ConnectionState::Disconnected;
        QTest::newRow("Authenticating") << ConnectionState::Authenticating;
        QTest::newRow("Connected") << ConnectionState::Connected;
    }

    void noAttemptOnceTheWindowLeftReconnecting()
    {
        QFETCH(ConnectionState, stateNow);

        QVERIFY(!attemptRuns(upTunnelDrop(), stateNow, true, firstAttemptAt));
    }

    void noAttemptAfterTheLast()
    {
        DropReconnect drop = upTunnelDrop();
        for (int i = 0; i < dropReconnectAttempts; ++i) {
            drop = afterAttemptStarted(drop);
        }

        QVERIFY(!attemptRuns(drop, ConnectionState::Reconnecting, true, droppedAt + 600000));
    }

    // An attempt while the network is still down fails its Portal prelogin: it ends
    // as a failed attempt, never treats the Portal as a Gateway (that would replace
    // the Gateway it was connected to, for this attempt and the next ones).
    void portalFailureEndsTheConnectOfAnAttempt()
    {
        QCOMPARE(afterPortalFailure(ConnectionState::Authenticating, ConnectStart::ReconnectAfterDrop), AfterPortalFailure::EndConnect);
    }

    // A Gateway switch knows the Portal works as a Portal (as before).
    void portalFailureEndsAGatewaySwitch()
    {
        QCOMPARE(afterPortalFailure(ConnectionState::SwitchingGateway, ConnectStart::User), AfterPortalFailure::EndConnect);
    }

    // A click on Connect may name a Gateway in the Portal field (as before), and so
    // does the reconnect after a service restart, which matches a click.
    void portalFailureOfAClickTriesThePortalAsAGateway_data()
    {
        QTest::addColumn<ConnectStart>("start");

        QTest::newRow("click") << ConnectStart::User;
        QTest::newRow("after a service restart") << ConnectStart::ReconnectAfterRestart;
    }

    void portalFailureOfAClickTriesThePortalAsAGateway()
    {
        QFETCH(ConnectStart, start);

        QCOMPARE(afterPortalFailure(ConnectionState::Authenticating, start), AfterPortalFailure::TryPortalAsGateway);
    }

    // While an attempt is pending the window shows Reconnecting with Disconnect
    // enabled: the click cancels the attempts and never calls the service, which
    // has no Tunnel to take down.
    void disconnectClickCancelsThePendingAttempts()
    {
        QCOMPARE(connectRequestFor(ConnectionState::Reconnecting, true), ConnectRequest::CancelReconnect);
    }

    // The same click while openconnect itself retries takes the Tunnel down, as before.
    void disconnectClickStopsOpenconnectOtherwise()
    {
        QCOMPARE(connectRequestFor(ConnectionState::Reconnecting, false), ConnectRequest::Disconnect);
        QCOMPARE(connectRequestFor(ConnectionState::Connected, false), ConnectRequest::Disconnect);
    }

    void connectClickConnects()
    {
        QCOMPARE(connectRequestFor(ConnectionState::Disconnected, false), ConnectRequest::Connect);
    }

    void clickIsIgnoredDuringALoginOrAConnection_data()
    {
        QTest::addColumn<ConnectionState>("state");

        QTest::newRow("Authenticating") << ConnectionState::Authenticating;
        QTest::newRow("Connecting") << ConnectionState::Connecting;
        QTest::newRow("Disconnecting") << ConnectionState::Disconnecting;
        QTest::newRow("SwitchingGateway") << ConnectionState::SwitchingGateway;
    }

    void clickIsIgnoredDuringALoginOrAConnection()
    {
        QFETCH(ConnectionState, state);

        QCOMPARE(connectRequestFor(state, false), ConnectRequest::Ignore);
    }
};

QTEST_APPLESS_MAIN(TestDropReconnect)
#include "tst_dropreconnect.moc"
