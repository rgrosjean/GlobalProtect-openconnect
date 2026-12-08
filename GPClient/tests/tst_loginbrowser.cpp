// Tests for the pure parts of the External Browser login: which gpclient argument is
// a globalprotectcallback URL handed over by the desktop.

#include <QtTest/QTest>

#include "loginbrowser.h"

class TestLoginBrowser : public QObject
{
    Q_OBJECT

private slots:
    void recognisesCallbackUrl_data()
    {
        QTest::addColumn<QString>("argument");
        QTest::addColumn<bool>("callback");

        QTest::newRow("CAS result") << "globalprotectcallback:cas-as=1&un=user&token=abc" << true;
        QTest::newRow("SAML result") << "globalprotectcallback:PGh0bWw+PC9odG1sPg==" << true;
        QTest::newRow("with slashes") << "globalprotectcallback://cas-as=1" << true;
        QTest::newRow("scheme in upper case") << "GlobalProtectCallback:test" << true;
        QTest::newRow("Portal host") << "vpn.example.com" << false;
        QTest::newRow("Portal URL") << "https://vpn.example.com/" << false;
        QTest::newRow("Portal with the scheme in its path") << "https://vpn.example.com/globalprotectcallback:x" << false;
        QTest::newRow("scheme without colon") << "globalprotectcallback" << false;
        QTest::newRow("empty") << "" << false;
    }

    void recognisesCallbackUrl()
    {
        QFETCH(QString, argument);
        QFETCH(bool, callback);

        QCOMPARE(loginbrowser::isCallbackUrl(argument), callback);
    }
};

QTEST_GUILESS_MAIN(TestLoginBrowser)
#include "tst_loginbrowser.moc"
