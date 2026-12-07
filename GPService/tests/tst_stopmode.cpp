// Tests which signal gpservice sends openconnect for each way a Tunnel is stopped.
// openconnect 9.12 detaches on SIGHUP, leaving the Gateway session alive, and logs
// out of the Gateway (logout.esp) on SIGTERM and SIGINT.

#include <csignal>

#include <QtTest/QTest>

#include "stopmode.h"

class TestStopMode : public QObject
{
    Q_OBJECT

private slots:
    void disconnectKeepsTheGatewaySession()
    {
        QCOMPARE(openconnectStopSignal(StopRequest::Disconnect), SIGHUP);
    }

    // gpservice got SIGTERM, SIGINT, SIGQUIT or SIGHUP itself (main.cpp sends each to
    // GPService::quit()): an upgrade, a restart or a shutdown.
    void serviceStopKeepsTheGatewaySession()
    {
        QCOMPARE(openconnectStopSignal(StopRequest::ServiceStop), SIGHUP);
    }

    void signOutLogsOutOfTheGateway()
    {
        QCOMPARE(openconnectStopSignal(StopRequest::SignOut), SIGTERM);
    }
};

QTEST_GUILESS_MAIN(TestStopMode)
#include "tst_stopmode.moc"
