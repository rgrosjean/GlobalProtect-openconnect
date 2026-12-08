#include <QtCore/QRandomGenerator>
#include <QtNetwork/QTcpSocket>

#include "loginpageserver.h"

LoginPageServer::LoginPageServer(QObject *parent) : QObject(parent)
{
    connect(&server, &QTcpServer::newConnection, this, &LoginPageServer::onNewConnection);
}

QUrl LoginPageServer::serve(const QByteArray &page)
{
    this->page = page;

    if (path.isEmpty()) {
        // 128 random bits: another local user cannot guess where the page is.
        QByteArray token(16, Qt::Uninitialized);
        QRandomGenerator::system()->generate(token.begin(), token.end());
        path = "/" + QString::fromLatin1(token.toHex());
    }

    if (!server.isListening() && !server.listen(QHostAddress::LocalHost, 0)) {
        return QUrl();
    }

    QUrl url;
    url.setScheme("http");
    url.setHost("127.0.0.1");
    url.setPort(server.serverPort());
    url.setPath(path);
    return url;
}

void LoginPageServer::onNewConnection()
{
    while (auto *socket = server.nextPendingConnection()) {
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        connect(socket, &QTcpSocket::readyRead, socket, [this, socket]() {
            // Answer once the request line has arrived; the rest of the request is not needed.
            if (!socket->canReadLine() || socket->property("answered").toBool()) {
                return;
            }
            socket->setProperty("answered", true);

            const auto requestLine = socket->readLine().split(' ');
            const bool found = requestLine.size() >= 2 && requestLine.at(0) == "GET" && requestLine.at(1) == path.toLatin1();

            const QByteArray body = found ? page : QByteArray();
            QByteArray response = found ? "HTTP/1.1 200 OK\r\n" : "HTTP/1.1 404 Not Found\r\n";
            response += "Content-Type: text/html; charset=utf-8\r\n"
                        "Cache-Control: no-store\r\n"
                        "Connection: close\r\n"
                        "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n";
            response += body;

            socket->write(response);
            socket->disconnectFromHost();
        });
    }
}
