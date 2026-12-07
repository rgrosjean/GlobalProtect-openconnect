// Tests for the saved Gateway Auth Cookie: whether a Connect opens the Tunnel with
// it or logs in, and what the client does when the Gateway rejects it.

#include <QtTest/QTest>

#include "savedcookie.h"

Q_DECLARE_METATYPE(GatewayAuth)
Q_DECLARE_METATYPE(AfterTunnelEnd)

namespace {

const bool quitting = true;
const bool notQuitting = false;
const QString savedCookie = "authcookie=0123456789abcdef&portal=GP-Portal&user=jdoe&domain=&computer=host&preferred-ip=";
const QString noSavedCookie;
const bool rejectedInThisConnect = true;
const bool notRejectedInThisConnect = false;

} // namespace

class TestSavedCookie : public QObject
{
    Q_OBJECT

private slots:
    void connectUsesTheSavedCookie()
    {
        QCOMPARE(gatewayAuthFor(savedCookie, notRejectedInThisConnect), GatewayAuth::UseSavedCookie);
    }

    void connectWithoutSavedCookieLogsIn()
    {
        QCOMPARE(gatewayAuthFor(noSavedCookie, notRejectedInThisConnect), GatewayAuth::LogIn);
    }

    // The delete can fail (no keychain): the cookie is still there, but the Connect
    // that saw it rejected logs in rather than trying it again.
    void connectLogsInOnceItsSavedCookieWasRejected()
    {
        QCOMPARE(gatewayAuthFor(savedCookie, rejectedInThisConnect), GatewayAuth::LogIn);
    }

    // The lines openconnect 9.12 prints when the Gateway refuses the cookie: main.c
    // for -EPERM (an "Invalid authentication cookie" error, HTTP 401 or 403), and
    // http.c for the HTTP status 512 GlobalProtect uses for an invalid cookie.
    void recognisesTheRejectionLines_data()
    {
        QTest::addColumn<QString>("line");

        QTest::newRow("cookie rejected") << "Cookie was rejected by server; exiting.";
        QTest::newRow("status 512") << "Unexpected 512 result from server";
    }

    void recognisesTheRejectionLines()
    {
        QFETCH(QString, line);
        QVERIFY(isCookieRejection(line));
    }

    void ignoresOtherLines_data()
    {
        QTest::addColumn<QString>("line");

        QTest::newRow("detached") << "User detached from session (SIGHUP); exiting.";
        QTest::newRow("cancelled") << "User cancelled (SIGINT/SIGTERM); exiting.";
        QTest::newRow("terminated") << "Session terminated by server; exiting.";
        QTest::newRow("other status") << "Unexpected 502 result from server";
        QTest::newRow("logout") << "Logout successful.";
        QTest::newRow("unexpected response") << "Got unexpected HTTP response: HTTP/1.1 502 Bad Gateway";
        QTest::newRow("connected") << "Connected as 10.0.0.2, using SSL, with ESP in progress";
        QTest::newRow("empty") << "";
    }

    void ignoresOtherLines()
    {
        QFETCH(QString, line);
        QVERIFY(!isCookieRejection(line));
    }

    void rejectedSavedCookieIsDeletedAndTheConnectLogsIn()
    {
        const TunnelRun run { .savedCookie = true, .cameUp = false, .cookieRejected = true };
        QCOMPARE(afterTunnelEnded(run, notQuitting), AfterTunnelEnd::DeleteCookieAndLogIn);
    }

    void tunnelEndingWithoutRejectionKeepsTheCookie_data()
    {
        QTest::addColumn<bool>("savedCookie");
        QTest::addColumn<bool>("cameUp");

        QTest::newRow("saved cookie, never up") << true << false;
        QTest::newRow("saved cookie, was up") << true << true;
        QTest::newRow("fresh cookie, never up") << false << false;
        QTest::newRow("fresh cookie, was up") << false << true;
    }

    void tunnelEndingWithoutRejectionKeepsTheCookie()
    {
        QFETCH(bool, savedCookie);
        QFETCH(bool, cameUp);
        const TunnelRun run { .savedCookie = savedCookie, .cameUp = cameUp, .cookieRejected = false };
        QCOMPARE(afterTunnelEnded(run, notQuitting), AfterTunnelEnd::KeepCookie);
    }

    // The Gateway rejected the cookie while the Tunnel was up (openconnect's own
    // reconnect was refused): the Connect is over, the cookie is dead.
    void cookieRejectedAfterTheTunnelWasUpIsDeletedWithoutLogin()
    {
        const TunnelRun run { .savedCookie = true, .cameUp = true, .cookieRejected = true };
        QCOMPARE(afterTunnelEnded(run, notQuitting), AfterTunnelEnd::DeleteCookie);
    }

    void cookieRejectedWhileQuittingIsDeletedWithoutLogin()
    {
        const TunnelRun run { .savedCookie = true, .cameUp = false, .cookieRejected = true };
        QCOMPARE(afterTunnelEnded(run, quitting), AfterTunnelEnd::DeleteCookie);
    }

    // A Connect whose saved cookie was rejected logs in once: the fresh cookie of that
    // login, if rejected too, ends the Connect instead of starting another login.
    void loginRunsOnceAfterARejection()
    {
        const TunnelRun withSavedCookie { .savedCookie = true, .cameUp = false, .cookieRejected = true };
        QCOMPARE(afterTunnelEnded(withSavedCookie, notQuitting), AfterTunnelEnd::DeleteCookieAndLogIn);

        // The delete failed: the keychain still holds the rejected cookie.
        QCOMPARE(gatewayAuthFor(savedCookie, rejectedInThisConnect), GatewayAuth::LogIn);

        const TunnelRun withFreshCookie { .savedCookie = false, .cameUp = false, .cookieRejected = true };
        QCOMPARE(afterTunnelEnded(withFreshCookie, notQuitting), AfterTunnelEnd::DeleteCookie);
    }
};

QTEST_GUILESS_MAIN(TestSavedCookie)
#include "tst_savedcookie.moc"
