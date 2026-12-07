#ifndef GLOBALPROTECTSERVICE_H
#define GLOBALPROTECTSERVICE_H

#include <QtCore/QObject>
#include <QtCore/QProcess>
#include <QtCore/QTimer>

#include "openconnectoutput.h"
#include "stopmode.h"
#include "tunnelevent.h"

static QList<QString> binaryPaths = QList<QString>() <<
    "/usr/local/bin/openconnect" <<
     "/usr/local/sbin/openconnect" <<
     "/usr/bin/openconnect" <<
     "/usr/sbin/openconnect" <<
     "/opt/bin/openconnect" <<
     "/opt/sbin/openconnect";

class GPService : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "com.yuezk.qt.GPService")
public:
    explicit GPService(QObject *parent = nullptr);
    ~GPService();

    void quit();

signals:
    void connected();      // the Tunnel is up, first or again after reconnecting()
    void disconnected();   // the openconnect process exited
    void reconnecting();   // the Tunnel was lost; openconnect retries until it gives up
    void error(QString errorMessage);
    void logAvailable(QString log);

public slots:
    void connect(QString server, QString username, QString passwd);
    void disconnect();  // ends the Tunnel and keeps the Gateway session
    void signOut();     // ends the Tunnel and logs out of the Gateway; nothing when no Tunnel is up
    int status();

private slots:
    void onProcessStarted();
    void onProcessError(QProcess::ProcessError error);
    void onProcessOutput();
    void onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void onPartialLineTimeout();

private:
    QProcess *openconnect;
    OpenconnectOutput output;
    QTimer *partialLineTimer;  // logs an unfinished line, such as a prompt, once openconnect goes quiet
    bool aboutToQuit = false;
    VpnStatus vpnStatus = VpnNotConnected;

    void log(QString msg);
    void stopOpenconnect(StopRequest request);
    void applyTunnelEvent(const QString &line);
    bool isValidVersion(QString &bin);
    static QString findBinary();
    static QString gatewaySetting(const QString &gateway, const char *key);
    static QStringList splitCommand(const QString &command);
};

#endif // GLOBALPROTECTSERVICE_H
