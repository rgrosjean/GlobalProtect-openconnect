#include <cstdlib>

#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QStandardPaths>
#include <plog/Log.h>
#include <plog/Init.h>
#include <plog/Appenders/ColorConsoleAppender.h>
#include <plog/Formatters/TxtFormatter.h>

#include "desktoptheme.h"
#include "privatelog.h"
#include "singleapplication.h"
#include "gpclient.h"
#include "vpn_dbus.h"
#include "vpn_json.h"
#include "enhancedwebview.h"
#include "gpcallbackhandler.h"
#include "gphelper.h"
#include "loginbrowser.h"
#include "sigwatch.h"
#include "version.h"

#define QT_AUTO_SCREEN_SCALE_FACTOR "QT_AUTO_SCREEN_SCALE_FACTOR"

int main(int argc, char *argv[])
{
    plog::ColorConsoleAppender<plog::TxtFormatter> consoleAppender(plog::streamStdErr);

    // The same log also goes to a rotating file (3 files of 1 MB each), so the
    // openconnect messages relayed by the service are kept when the client is started
    // from the desktop. No QApplication exists yet, so the path uses the generic cache
    // directory rather than one derived from the application name. The folder and the
    // files are private to the user (see privatelog.h).
    const QString logDir = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + "/gpclient";
    makeLogDirPrivate(logDir);
    const QString logFile = logDir + "/gpclient.log";
    PrivateRollingFileAppender fileAppender(logFile, 1000 * 1000, 3);

    plog::init(plog::debug, &consoleAppender).addAppender(&fileAppender);

    LOGI << "GlobalProtect started, version: " << VERSION;
    LOGI << "Writing the log to " << logFile;

    auto port = QString::fromLocal8Bit(qgetenv(ENV_CDP_PORT));
    auto hidpiSupport = QString::fromLocal8Bit(qgetenv(QT_AUTO_SCREEN_SCALE_FACTOR));

    if (port.isEmpty()) {
        qputenv(ENV_CDP_PORT, "12315");
    }

    if (hidpiSupport.isEmpty()) {
        qputenv(QT_AUTO_SCREEN_SCALE_FACTOR, "1");
    }

    GPCallbackHandler::registerScheme();

    // A second gpclient runs as a secondary instance only long enough to hand its
    // globalprotectcallback URL to the running one, or RAISE_MESSAGE (SingleApplication
    // drops an empty message). The running one raises its window unless a waiting
    // login takes the URL.
    static const QByteArray RAISE_MESSAGE = "raise";
    SingleApplication app(argc, argv, true);
    if (app.isSecondary()) {
        QByteArray message = RAISE_MESSAGE;
        for (const auto &argument : app.arguments().mid(1)) {
            if (loginbrowser::isCallbackUrl(argument)) {
                message = argument.toUtf8();
                break;
            }
        }
        LOGI << "gpclient is already running, "
            << (message == RAISE_MESSAGE ? "raising its window" : "handing it the " + QString(loginbrowser::CALLBACK_SCHEME) + " URL");
        const bool sent = app.sendMessage(message, 1000);
        if (!sent) {
            LOGE << "Could not reach the running gpclient";
        }
        // Leave as SingleApplication does for a second instance, without destroying
        // app: a secondary that returned from main() left the next gpclient unable
        // to find the running one.
        std::exit(sent ? EXIT_SUCCESS : EXIT_FAILURE);
    }
    app.setQuitOnLastWindowClosed(false);

    GPCallbackHandler::install();

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument("server", "The URL of the VPN server. Optional.");
    parser.addPositionalArgument("gateway", "The URL of the specific VPN gateway. Optional.");
    parser.addOptions({
      {"json", "Write the result of the handshake with the GlobalConnect server to stdout as JSON and terminate. Useful for scripting."},
      {"now", "Do not show the dialog with the connect button; connect immediately instead."},
      {"start-minimized", "Launch the client minimized."},
      {"reset", "Reset the client's settings."},
    });
    parser.process(app);

    // With no gpclient running, a globalprotectcallback URL has no login to finish.
    QStringList positional;
    for (const auto &argument : parser.positionalArguments()) {
        if (loginbrowser::isCallbackUrl(argument)) {
            LOGI << "No login is waiting, ignoring the " << loginbrowser::CALLBACK_SCHEME
                << " URL " << gpclient::helper::redact(argument);
        } else {
            positional << argument;
        }
    }

    auto *vpn = parser.isSet("json") // yes it leaks, but this is cleared on exit anyway
      ? static_cast<IVpn*>(new VpnJson(nullptr)) // Print to stdout and exit
      : static_cast<IVpn*>(new VpnDbus(nullptr)); // Contact GPService daemon via dbus
    // Catppuccin Latte or Mocha, following the desktop's light or dark setting.
    DesktopTheme desktopTheme;
    GPClient w(nullptr, vpn, desktopTheme.current());
    QObject::connect(&desktopTheme, &DesktopTheme::changed, &w, &GPClient::applyTheme);

    if (positional.size() > 0) {
      w.portal(positional.at(0));
    }
    if (positional.size() > 1) {
      GPGateway gw;
      gw.setName(positional.at(1));
      gw.setAddress(positional.at(1));
      w.setCurrentGateway(gw);
    }

    QObject::connect(&app, &SingleApplication::receivedMessage, &w, [&w](quint32, const QByteArray &message) {
        // A login finished in the External Browser goes on without the main window,
        // which --json and --now never show.
        const auto argument = QString::fromUtf8(message);
        if (loginbrowser::isCallbackUrl(argument) && GPCallbackHandler::instance()->notify(QUrl(argument))) {
            return;
        }
        w.activate();
    });

    UnixSignalWatcher sigwatch;
    sigwatch.watchForSignal(SIGINT);
    sigwatch.watchForSignal(SIGTERM);
    sigwatch.watchForSignal(SIGQUIT);
    sigwatch.watchForSignal(SIGHUP);
    QObject::connect(&sigwatch, &UnixSignalWatcher::unixSignal, &w, &GPClient::quit);

    if (parser.isSet("json")) {
        QObject::connect(static_cast<VpnJson*>(vpn), &VpnJson::connected, &w, &GPClient::quit);
    }

    if (parser.isSet("reset")) {
        w.reset();
    }

    if (parser.isSet("now")) {
      w.doConnect();
    } else if (parser.isSet("start-minimized")) {
      w.showMinimized();
    } else {
      w.show();
    }

    return app.exec();
}
