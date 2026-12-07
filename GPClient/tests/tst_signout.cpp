// Tests for Sign Out: what it does with and without a Tunnel up, with an old
// gpservice that has no signOut(), and when it is enabled.

#include <QtTest/QTest>

#include "signout.h"

Q_DECLARE_METATYPE(ConnectionState)
Q_DECLARE_METATYPE(SignOutStep)

namespace {

const QString gatewayA = "gw-a.example.com";
const QString gatewayB = "gw-b.example.com";
const QString gatewayWithoutCookie = "gw-c.example.com";
const QString cookieA = "authcookie=aaaa&portal=GP-Portal&user=jdoe&domain=&computer=host&preferred-ip=";
const QString cookieB = "authcookie=bbbb&portal=GP-Portal&user=jdoe&domain=&computer=host&preferred-ip=";

// Records what Sign Out asks of gpservice, the keychain and the Gateways.
struct FakeService {
    bool hasSignOut { true };
    QMap<QString, QString> cookies;  // the keychain, by Gateway address
    QStringList undeletable;         // Gateways whose cookie the keychain fails to delete

    QStringList serviceCalls;
    QStringList posts;    // "<address> <cookie>"
    QStringList deleted;

    SignOutCalls calls()
    {
        return {
            .signOut = [this] { serviceCalls << "signOut"; return hasSignOut; },
            .disconnect = [this] { serviceCalls << "disconnect"; },
            .savedCookie = [this](const QString &address) { return cookies.value(address); },
            .postLogout = [this](const QString &address, const QString &cookie) { posts << address + " " + cookie; },
            .deleteCookie = [this](const QString &address) {
                deleted << address;
                return !undeletable.contains(address);
            },
        };
    }
};

} // namespace

class TestSignOut : public QObject
{
    Q_OBJECT

private slots:
    void signOutStepFollowsTheTunnel_data()
    {
        QTest::addColumn<ConnectionState>("state");
        QTest::addColumn<SignOutStep>("step");

        QTest::newRow("connected") << ConnectionState::Connected << SignOutStep::StopTunnelAndLogOut;
        QTest::newRow("reconnecting") << ConnectionState::Reconnecting << SignOutStep::StopTunnelAndLogOut;
        // gpservice ignores signOut() during a Disconnect: openconnect already got
        // SIGHUP, which keeps the session, so the client logs out once it exited.
        QTest::newRow("disconnecting") << ConnectionState::Disconnecting << SignOutStep::WaitForTunnelEnd;
        QTest::newRow("disconnected") << ConnectionState::Disconnected << SignOutStep::PostLogout;
        // A Connect will leave a Gateway session, or none: Sign Out runs once it ends,
        // as StopTunnelAndLogOut (connected) or PostLogout (disconnected) above.
        QTest::newRow("authenticating") << ConnectionState::Authenticating << SignOutStep::WaitForConnectEnd;
        QTest::newRow("connecting") << ConnectionState::Connecting << SignOutStep::WaitForConnectEnd;
        QTest::newRow("switching gateway") << ConnectionState::SwitchingGateway << SignOutStep::WaitForConnectEnd;
    }

    void signOutStepFollowsTheTunnel()
    {
        QFETCH(ConnectionState, state);
        QFETCH(SignOutStep, step);
        QCOMPARE(signOutStepFor(state), step);
    }

    void signOutIsEnabledByASavedCookieOrATunnel_data()
    {
        QTest::addColumn<ConnectionState>("state");
        QTest::addColumn<bool>("cookieSaved");
        QTest::addColumn<bool>("enabled");

        QTest::newRow("no Tunnel, no cookie") << ConnectionState::Disconnected << false << false;
        QTest::newRow("no Tunnel, a cookie") << ConnectionState::Disconnected << true << true;
        QTest::newRow("Tunnel up, no cookie") << ConnectionState::Connected << false << true;
        QTest::newRow("Tunnel lost, no cookie") << ConnectionState::Reconnecting << false << true;
        // A Disconnect keeps the session, but without a saved cookie there is
        // nothing left to log out with.
        QTest::newRow("disconnecting, no cookie") << ConnectionState::Disconnecting << false << false;
        QTest::newRow("disconnecting, a cookie") << ConnectionState::Disconnecting << true << true;
        // A Connect will leave a Gateway session to end, even without a cookie saved yet.
        QTest::newRow("logging in, no cookie") << ConnectionState::Authenticating << false << true;
        QTest::newRow("connecting, no cookie") << ConnectionState::Connecting << false << true;
        QTest::newRow("switching gateway, no cookie") << ConnectionState::SwitchingGateway << false << true;
    }

    void signOutIsEnabledByASavedCookieOrATunnel()
    {
        QFETCH(ConnectionState, state);
        QFETCH(bool, cookieSaved);
        QFETCH(bool, enabled);
        QCOMPARE(signOutEnabled(state, cookieSaved), enabled);
    }

    void withATunnelUpSignOutStopsItAndDeletesEveryCookie()
    {
        FakeService fake;
        fake.cookies = { { gatewayA, cookieA }, { gatewayB, cookieB } };

        const QStringList notDeleted = runSignOut(SignOutStep::StopTunnelAndLogOut, { gatewayA, gatewayB }, fake.calls());

        QCOMPARE(fake.serviceCalls, QStringList { "signOut" });
        QVERIFY(fake.posts.isEmpty());  // openconnect logs out itself
        QCOMPARE(fake.deleted, (QStringList { gatewayA, gatewayB }));
        QVERIFY(notDeleted.isEmpty());
    }

    // gpservice keeps running the old binary after an upgrade until it is restarted.
    // Its disconnect() still logs out. A signOut() that failed otherwise falls back too.
    void anOldServiceSignsOutThroughDisconnect()
    {
        FakeService fake;
        fake.hasSignOut = false;
        fake.cookies = { { gatewayA, cookieA } };

        runSignOut(SignOutStep::StopTunnelAndLogOut, { gatewayA }, fake.calls());

        QCOMPARE(fake.serviceCalls, (QStringList { "signOut", "disconnect" }));
        QCOMPARE(fake.deleted, QStringList { gatewayA });
    }

    void withoutATunnelSignOutPostsTheLogoutPerSavedCookie()
    {
        FakeService fake;
        fake.cookies = { { gatewayA, cookieA }, { gatewayB, cookieB } };

        runSignOut(SignOutStep::PostLogout, { gatewayA, gatewayB, gatewayWithoutCookie }, fake.calls());

        QVERIFY(fake.serviceCalls.isEmpty());
        QCOMPARE(fake.posts, (QStringList { gatewayA + " " + cookieA, gatewayB + " " + cookieB }));
        QCOMPARE(fake.deleted, (QStringList { gatewayA, gatewayB, gatewayWithoutCookie }));
    }

    // The fake Gateways never answer, as with Wi-Fi off: the cookies are deleted
    // anyway, without waiting for an answer.
    void signOutDeletesTheCookiesWhenNoGatewayAnswers()
    {
        FakeService fake;
        fake.cookies = { { gatewayA, cookieA }, { gatewayB, cookieB } };

        runSignOut(SignOutStep::PostLogout, { gatewayA, gatewayB }, fake.calls());

        QCOMPARE(fake.deleted, (QStringList { gatewayA, gatewayB }));
    }

    void signOutReportsTheCookiesItCouldNotDelete()
    {
        FakeService fake;
        fake.cookies = { { gatewayA, cookieA }, { gatewayB, cookieB } };
        fake.undeletable = { gatewayB };

        QCOMPARE(runSignOut(SignOutStep::PostLogout, { gatewayA, gatewayB }, fake.calls()), QStringList { gatewayB });
    }

    void signOutDoesNothingWhenItIsNotItsTurn_data()
    {
        QTest::addColumn<SignOutStep>("step");
        QTest::newRow("wait for the Tunnel end") << SignOutStep::WaitForTunnelEnd;
        QTest::newRow("wait for the Connect end") << SignOutStep::WaitForConnectEnd;
    }

    void signOutDoesNothingWhenItIsNotItsTurn()
    {
        QFETCH(SignOutStep, step);
        FakeService fake;
        fake.cookies = { { gatewayA, cookieA } };

        runSignOut(step, { gatewayA }, fake.calls());

        QVERIFY(fake.serviceCalls.isEmpty());
        QVERIFY(fake.posts.isEmpty());
        QVERIFY(fake.deleted.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestSignOut)
#include "tst_signout.moc"
