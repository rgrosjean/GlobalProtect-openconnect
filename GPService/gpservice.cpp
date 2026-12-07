#include <QtCore/QFileInfo>
#include <QtCore/QDateTime>
#include <QtCore/QVariant>
#include <QtCore/QRegularExpression>
#include <QtCore/QRegularExpressionMatch>
#include <QtDBus/QtDBus>

#include <cerrno>
#include <csignal>
#include <cstring>
#include <sys/types.h>

#include "INIReader.h"
#include "gpservice.h"
#include "gpserviceadaptor.h"
#include "processerror.h"
#include "tunnelevent.h"

GPService::GPService(QObject *parent)
    : QObject(parent)
    , openconnect(new QProcess)
    , partialLineTimer(new QTimer(this))
{
    // Register the DBus service
    new GPServiceAdaptor(this);
    QDBusConnection dbus = QDBusConnection::systemBus();
    dbus.registerObject("/", this);
    dbus.registerService("com.yuezk.qt.GPService");

    // Setup the openconnect process
    QObject::connect(openconnect, &QProcess::started, this, &GPService::onProcessStarted);
    QObject::connect(openconnect, &QProcess::errorOccurred, this, &GPService::onProcessError);
    // openconnect prints errors, such as a dead peer, on stderr and progress on stdout.
    // One merged channel keeps them in the order they were printed, so a recovery
    // message is never read before the loss it follows.
    openconnect->setProcessChannelMode(QProcess::MergedChannels);
    QObject::connect(openconnect, &QProcess::readyReadStandardOutput, this, &GPService::onProcessOutput);
    QObject::connect(openconnect, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, &GPService::onProcessFinished);

    // Long enough for the rest of a line split across reads to arrive, so normal
    // lines are logged whole; short enough to show a prompt while openconnect waits.
    partialLineTimer->setSingleShot(true);
    partialLineTimer->setInterval(500);
    QObject::connect(partialLineTimer, &QTimer::timeout, this, &GPService::onPartialLineTimeout);
}

GPService::~GPService()
{
    delete openconnect;
}

QString GPService::findBinary()
{
    for (auto& binaryPath : binaryPaths) {
        if (QFileInfo::exists(binaryPath)) {
            return binaryPath;
        }
    }
    return nullptr;
}

// Reads a key of /etc/gpservice/gp.conf from the gateway's section, falling back
// to the [*] section.
QString GPService::gatewaySetting(const QString &gateway, const char *key)
{
    INIReader reader("/etc/gpservice/gp.conf");

    if (reader.ParseError() < 0) {
        return "";
    }

    std::string defaultValue = reader.Get("*", key, "");
    std::string value = reader.Get(gateway.toStdString(), key, defaultValue);

    return QString::fromStdString(value);
}

/* Port from https://github.com/qt/qtbase/blob/11d1dcc6e263c5059f34b44d531c9ccdf7c0b1d6/src/corelib/io/qprocess.cpp#L2115 */
QStringList GPService::splitCommand(const QString &command)
{
    QStringList args;
    QString tmp;
    int quoteCount = 0;
    bool inQuote = false;

    // handle quoting. tokens can be surrounded by double quotes
    // "hello world". three consecutive double quotes represent
    // the quote character itself.
    for (int i = 0; i < command.size(); ++i) {
        if (command.at(i) == QLatin1Char('"')) {
            ++quoteCount;
            if (quoteCount == 3) {
                // third consecutive quote
                quoteCount = 0;
                tmp += command.at(i);
            }
            continue;
        }
        if (quoteCount) {
            if (quoteCount == 1)
                inQuote = !inQuote;
            quoteCount = 0;
        }
        if (!inQuote && command.at(i).isSpace()) {
            if (!tmp.isEmpty()) {
                args += tmp;
                tmp.clear();
            }
        } else {
            tmp += command.at(i);
        }
    }
    if (!tmp.isEmpty())
        args += tmp;

    return args;
}

// gpservice got SIGTERM, SIGINT, SIGQUIT or SIGHUP: an upgrade, a restart or a
// shutdown. The Tunnel ends and the Gateway session stays alive for the next one.
void GPService::quit()
{
    if (openconnect->state() == QProcess::NotRunning) {
        exit(0);
    } else {
        aboutToQuit = true;
        stopOpenconnect(StopRequest::ServiceStop);
    }
}

void GPService::connect(QString server, QString username, QString passwd)
{
    if (vpnStatus != VpnNotConnected) {
        log("VPN status is: " + QString::number(vpnStatus));
        return;
    }

    QString bin = findBinary();
    if (bin == nullptr) {
        log("Could not find openconnect binary, make sure openconnect is installed, exiting.");
        emit error("The OpenConect CLI was not found, make sure it has been installed!");
        return;
    }

    if (!isValidVersion(bin)) {
        return;
    }

    const QString extraArgs = gatewaySetting(server, "openconnect-args");
    log(QString("Got extra OpenConnect args for server: %1, %2").arg(server, extraArgs.isEmpty() ? "<empty>" : extraArgs));

    // The vpnc-script hook gpservice-resolved sends queries for these domains to
    // the VPN's DNS servers, even when another VPN claims every other query.
    const QString dnsDomains = gatewaySetting(server, "dns-domains");
    log(QString("Got DNS domains for server: %1, %2").arg(server, dnsDomains.isEmpty() ? "<empty>" : dnsDomains));
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("GPSERVICE_DNS_DOMAINS", dnsDomains);
    openconnect->setProcessEnvironment(env);

    QStringList args;
    args << QCoreApplication::arguments().mid(1)
         << "--protocol=gp"
         << splitCommand(extraArgs)
         << "-u" << username
         << "--cookie-on-stdin"
         << server;

    log("Start process with arguments: " + args.join(", "));

    output.clear();
    openconnect->start(bin, args);
    openconnect->write((passwd + "\n").toUtf8());
}

bool GPService::isValidVersion(QString &bin) {
    QProcess p;
    p.start(bin, QStringList("--version"));
    p.waitForFinished();
    QString output = p.readAllStandardError() + p.readAllStandardOutput();

    QRegularExpression re("v(\\d+).*?(\\s|\\n)");
    QRegularExpressionMatch match = re.match(output);

    if (match.hasMatch()) {
        log("Output of `openconnect --version`: " + output);

        QString fullVersion = match.captured(0);
        QString majorVersion = match.captured(1);

        if (majorVersion.toInt() < 8) {
            emit error("The OpenConnect version must greater than v8.0.0, got " + fullVersion);
            return false;
        }
    } else {
        log("Failed to parse the OpenConnect version from " + output);
    }

    return true;
}

void GPService::disconnect()
{
    stopOpenconnect(StopRequest::Disconnect);
}

// With no Tunnel up there is nothing for openconnect to log out of: the client
// logs out of the Gateways itself.
void GPService::signOut()
{
    stopOpenconnect(StopRequest::SignOut);
}

// Sends openconnect the stop signal for the request, once per process: openconnect
// acts on the first stop signal only, so a Sign Out while a Disconnect is under way
// can no longer log out. QProcess::terminate() only sends SIGTERM, hence kill().
void GPService::stopOpenconnect(StopRequest request)
{
    if (openconnect->state() == QProcess::NotRunning) {
        return;
    }
    if (vpnStatus == VpnDisconnecting) {
        log("openconnect is already stopping, the new stop request is ignored.");
        return;
    }

    const pid_t pid = static_cast<pid_t>(openconnect->processId());
    if (pid <= 0) {
        // kill() with 0 or -1 would signal gpservice's own process group, or every process.
        log("Cannot stop openconnect: no process ID yet.");
        return;
    }

    vpnStatus = VpnDisconnecting;
    const int signal = openconnectStopSignal(request);
    log(request == StopRequest::SignOut
        ? "Stopping openconnect with SIGTERM: it logs out of the Gateway."
        : "Stopping openconnect with SIGHUP: the Gateway session stays alive.");
    if (::kill(pid, signal) != 0) {
        log(QString("Could not signal openconnect: %1").arg(strerror(errno)));
    }
}

int GPService::status()
{
    return static_cast<int>(vpnStatus);
}

void GPService::onProcessStarted()
{
    log("Openconnect started successfully, PID=" + QString::number(openconnect->processId()));
    vpnStatus = VpnConnecting;
}

void GPService::onProcessError(QProcess::ProcessError error)
{
    log("Error occurred: " + QVariant::fromValue(error).toString());
    // A crash also ends in onProcessFinished, which reports the disconnect: reporting
    // it here too would end a Gateway switch while the new Gateway login runs.
    if (errorEndsProcess(error)) {
        vpnStatus = VpnNotConnected;
        emit disconnected();
    }
}

// Matches whole lines only: a line split across two reads stays buffered until its
// end arrives, so a message is never matched in two halves. An unfinished line is
// still logged once openconnect goes quiet (see onPartialLineTimeout).
void GPService::onProcessOutput()
{
    for (const OutputLine &line : output.append(openconnect->readAll())) {
        if (!line.unlogged.isEmpty()) {
            log(line.unlogged);
        }
        applyTunnelEvent(line.text);
    }
    partialLineTimer->start();
}

// openconnect printed a line without a newline and went quiet: usually a prompt it
// waits on, such as the one to accept an untrusted Gateway certificate.
void GPService::onPartialLineTimeout()
{
    const QString partial = output.takePartial();
    if (!partial.isEmpty()) {
        log(partial);
    }
}

// Moves the status along what an openconnect line says about the Tunnel.
void GPService::applyTunnelEvent(const QString &line)
{
    const TunnelTransition next = tunnelTransition(vpnStatus, tunnelEventFor(line));
    vpnStatus = next.status;

    switch (next.signal) {
    case TunnelSignal::Connected:
        emit connected();
        break;
    case TunnelSignal::Recovered:
        log("The Tunnel is back up.");
        emit connected();
        break;
    case TunnelSignal::Reconnecting:
        log("The Tunnel was lost, openconnect is reconnecting.");
        emit reconnecting();
        break;
    case TunnelSignal::None:
        break;
    }
}

void GPService::onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    // Output not read yet, and a last line without a newline.
    partialLineTimer->stop();
    for (const OutputLine &line : output.append(openconnect->readAll())) {
        if (!line.unlogged.isEmpty()) {
            log(line.unlogged);
        }
    }
    onPartialLineTimeout();
    log("Openconnect process exited with code " + QString::number(exitCode) + " and exit status " + QVariant::fromValue(exitStatus).toString());
    vpnStatus = VpnNotConnected;
    emit disconnected();

    if (aboutToQuit) {
        exit(0);
    };
}

void GPService::log(QString msg)
{
    emit logAvailable(msg);
}
