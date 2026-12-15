// Tests for the pure parts of the External Browser login: which gpclient argument is
// a globalprotectcallback URL handed over by the desktop.

#include <QtTest/QTest>
#include <QtCore/QFile>
#include <QtCore/QTemporaryDir>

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

    // The official client's values: 1 asks for a login in the External Browser,
    // -10 (Portal) and 0 (Gateway) for one in the embedded browser.
    void preloginDefaultBrowser_data()
    {
        QTest::addColumn<loginbrowser::PreloginTarget>("target");
        QTest::addColumn<bool>("externalBrowser");
        QTest::addColumn<QString>("value");

        QTest::newRow("Portal, External Browser") << loginbrowser::PreloginTarget::Portal << true << "1";
        QTest::newRow("Gateway, External Browser") << loginbrowser::PreloginTarget::Gateway << true << "1";
        QTest::newRow("Portal, embedded browser") << loginbrowser::PreloginTarget::Portal << false << "-10";
        QTest::newRow("Gateway, embedded browser") << loginbrowser::PreloginTarget::Gateway << false << "0";
    }

    void preloginDefaultBrowser()
    {
        QFETCH(loginbrowser::PreloginTarget, target);
        QFETCH(bool, externalBrowser);
        QFETCH(QString, value);

        QCOMPARE(loginbrowser::preloginDefaultBrowser(target, externalBrowser), value);
    }

    void discoversInstalledBrowsers()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const auto writeDesktopFile = [&dir](const QString &fileName, const QByteArray &contents) {
            QFile file(dir.filePath(fileName));
            if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
                return false;
            }
            return file.write(contents) == contents.size();
        };

        QVERIFY(writeDesktopFile("chromium.desktop",
            "[Desktop Entry]\nName=Chromium\nExec=/snap/bin/chromium %U\nMimeType=x-scheme-handler/https;\n"));
        QVERIFY(writeDesktopFile("hidden.desktop",
            "[Desktop Entry]\nName=Hidden\nExec=hidden %U\nMimeType=x-scheme-handler/https;\nNoDisplay=true\n"));
        QVERIFY(writeDesktopFile("not-browser.desktop",
            "[Desktop Entry]\nName=Not a browser\nExec=app\nMimeType=text/plain;\n"));
        QVERIFY(writeDesktopFile("duplicate.desktop",
            "[Desktop Entry]\nName=Chromium\nExec=/snap/bin/chromium %U\nMimeType=x-scheme-handler/https;\n"));
        QVERIFY(writeDesktopFile("action-only.desktop",
            "[Desktop Entry]\nName=Action only\nExec=app\n[Desktop Action Open]\nMimeType=x-scheme-handler/https;\n"));

        const auto browsers = loginbrowser::installedBrowsers({dir.path()});
        QCOMPARE(browsers.size(), 1);
        QCOMPARE(browsers.first().name, "Chromium");
        QCOMPARE(browsers.first().exec, "/snap/bin/chromium %U");
    }

    void buildsLaunchArguments()
    {
        const QString url = "https://identity.example/login";
        QCOMPARE(loginbrowser::launchArguments("/snap/bin/chromium %U", url),
                 QStringList({"/snap/bin/chromium", url}));
        QCOMPARE(loginbrowser::launchArguments("browser %i %u %F", url),
                 QStringList({"browser", url, url}));
    }
};

QTEST_GUILESS_MAIN(TestLoginBrowser)
#include "tst_loginbrowser.moc"
