// Tests that the SAML login window owns its web view exactly once: the view is
// deleted with the window, and a view that closed itself before (it has
// Qt::WA_DeleteOnClose) is not deleted a second time nor used afterwards.

#include <QtCore/QPointer>
#include <QtTest/QSignalSpy>
#include <QtTest/QTest>
#include <QtWidgets/QApplication>

#include "enhancedwebview.h"
#include "samlloginwindow.h"

class TestSAMLLoginWindow : public QObject
{
    Q_OBJECT

private slots:
    // Qt would delete the view anyway as a child of the window, but only once
    // the window is down to a plain QWidget. The destructor must delete it
    // earlier, while the window is still a SAMLLoginWindow (see
    // CODING_STANDARDS.md).
    void deletesWebViewWhileWindowIsWhole()
    {
        auto *window = new SAMLLoginWindow;
        QPointer<EnhancedWebView> view = window->findChild<EnhancedWebView *>();
        QVERIFY(view);

        bool destroyed = false;
        bool windowWasWhole = false;
        connect(view, &QObject::destroyed, this, [&]() {
            destroyed = true;
            windowWasWhole = qobject_cast<SAMLLoginWindow *>(window) != nullptr;
        });

        delete window;

        QVERIFY(destroyed);
        QVERIFY(windowWasWhole);
    }

    // Before the fix, the destructor deleted the freed view again and crashed.
    void webViewClosedBeforeWindowIsNotDeletedTwice()
    {
        auto *window = new SAMLLoginWindow;
        QPointer<EnhancedWebView> view = window->findChild<EnhancedWebView *>();
        QVERIFY(view);

        view->close();
        QTRY_VERIFY(view.isNull());

        delete window;
    }

    // A view that closed itself cannot load the login page: login() reports a
    // failure instead of using the null view. The failure is ERR002, the code
    // PortalAuthenticator retries with a new window.
    void loginAfterWebViewClosedFails()
    {
        auto *window = new SAMLLoginWindow;
        QPointer<EnhancedWebView> view = window->findChild<EnhancedWebView *>();
        QVERIFY(view);

        view->close();
        QTRY_VERIFY(view.isNull());

        QSignalSpy failSpy(window, &SAMLLoginWindow::fail);
        window->login("POST", "<html></html>", "https://portal.example.com");

        QCOMPARE(failSpy.count(), 1);
        QCOMPARE(failSpy.at(0).at(0).toString(), QString("ERR002"));

        delete window;
    }

    // A SAML login that completes without the window is no login prompt: only a
    // shown window stops the reconnect after a drop (see dropreconnect.h).
    void reportsWhenTheWindowIsShown()
    {
        auto *window = new SAMLLoginWindow;
        QSignalSpy shownSpy(window, &SAMLLoginWindow::shown);
        QCOMPARE(shownSpy.count(), 0);

        window->show();

        QCOMPARE(shownSpy.count(), 1);
        delete window;
    }
};

int main(int argc, char *argv[])
{
    // Qt WebEngine needs this set before the application is created.
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    QApplication app(argc, argv);
    TestSAMLLoginWindow test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_samlloginwindow.moc"
