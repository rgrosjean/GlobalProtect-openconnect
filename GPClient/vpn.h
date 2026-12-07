#ifndef VPN_H
#define VPN_H
#include <QtCore/QObject>
#include <QtCore/QString>

class IVpn
{
public:
    virtual ~IVpn() = default;

    virtual void connect(const QString &preferredServer, const QList<QString> &servers, const QString &username, const QString &passwd) = 0;
    virtual void disconnect() = 0;  // ends the Tunnel and keeps the Gateway session
    // Ends the Tunnel and logs out of the Gateway. False when the service has no
    // signOut() (an old gpservice): the caller falls back to disconnect().
    virtual bool signOut() = 0;
    virtual int status() = 0;

// signals: // SIGNALS
//     virtual void connected();
//     virtual void disconnected();
//     virtual void reconnecting();
//     virtual void error(const QString &errorMessage);
//     virtual void logAvailable(const QString &log);
};

Q_DECLARE_INTERFACE(IVpn, "IVpn") // define this out of namespace scope

#endif
