#ifndef LOGINPAGESERVER_H
#define LOGINPAGESERVER_H

#include <QtCore/QByteArray>
#include <QtCore/QUrl>
#include <QtNetwork/QTcpServer>

// Serves the page of a POST login (a form that posts itself to the identity
// provider) to the External Browser, on 127.0.0.1 at an unguessable path. A file
// would not do: a snap or Flatpak browser cannot read the host's /tmp.
class LoginPageServer : public QObject
{
    Q_OBJECT

public:
    explicit LoginPageServer(QObject *parent = nullptr);

    // Starts serving page and returns its URL; an empty URL if no port could be opened.
    QUrl serve(const QByteArray &page);

private:
    QTcpServer server;
    QByteArray page;
    QString path;

    void onNewConnection();
};

#endif // LOGINPAGESERVER_H
