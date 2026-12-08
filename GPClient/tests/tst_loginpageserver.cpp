// Tests for the page that hands a POST login to the External Browser: it is served
// on 127.0.0.1 at an unguessable path, and nowhere else.

#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>
#include <QtTest/QSignalSpy>
#include <QtTest/QTest>

#include "loginpageserver.h"

class TestLoginPageServer : public QObject
{
    Q_OBJECT

    QNetworkAccessManager network;

    QNetworkReply *get(const QUrl &url)
    {
        auto *reply = network.get(QNetworkRequest(url));
        QSignalSpy finished(reply, &QNetworkReply::finished);
        if (!reply->isFinished()) {
            finished.wait(5000);
        }
        return reply;
    }

private slots:
    void servesThePageOnLoopback()
    {
        LoginPageServer server;
        const QUrl url = server.serve("<html><body>login form</body></html>");

        QCOMPARE(url.scheme(), QString("http"));
        QCOMPARE(url.host(), QString("127.0.0.1"));

        auto *reply = get(url);
        QCOMPARE(reply->error(), QNetworkReply::NoError);
        QVERIFY(reply->header(QNetworkRequest::ContentTypeHeader).toString().startsWith("text/html"));
        QCOMPARE(reply->readAll(), QByteArray("<html><body>login form</body></html>"));
        reply->deleteLater();
    }

    // Open again loads the page a second time.
    void servesThePageAgain()
    {
        LoginPageServer server;
        const QUrl url = server.serve("<html>page</html>");

        auto *first = get(url);
        auto *second = get(url);
        QCOMPARE(second->error(), QNetworkReply::NoError);
        QCOMPARE(second->readAll(), QByteArray("<html>page</html>"));
        first->deleteLater();
        second->deleteLater();
    }

    void refusesAnotherPath()
    {
        LoginPageServer server;
        QUrl url = server.serve("<html>page</html>");
        url.setPath("/");

        auto *reply = get(url);
        QCOMPARE(reply->error(), QNetworkReply::ContentNotFoundError);
        QVERIFY(reply->readAll().isEmpty());
        reply->deleteLater();
    }

    void pathIsUnguessable()
    {
        LoginPageServer first;
        LoginPageServer second;

        const QString firstPath = first.serve("a").path();
        QVERIFY(firstPath.length() >= 33);
        QVERIFY(firstPath != second.serve("a").path());
    }
};

QTEST_GUILESS_MAIN(TestLoginPageServer)
#include "tst_loginpageserver.moc"
