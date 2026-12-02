// Tests that the SAML login window owns its web view exactly once: the view is
// deleted with the window, and a view that closed itself before (it has
// Qt::WA_DeleteOnClose) is not deleted a second time.

#include <QtCore/QPointer>
#include <QtTest/QTest>
#include <QtWidgets/QApplication>

#include "enhancedwebview.h"
#include "samlloginwindow.h"

class TestSAMLLoginWindow : public QObject
{
    Q_OBJECT

private slots:
    void deletesWebViewWithWindow()
    {
        auto *window = new SAMLLoginWindow;
        QPointer<EnhancedWebView> view = window->findChild<EnhancedWebView *>();
        QVERIFY(view);

        delete window;

        QVERIFY(view.isNull());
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
