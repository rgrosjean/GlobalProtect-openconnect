#include "loginbrowser.h"

#include <QtCore/QDirIterator>
#include <QtCore/QFile>
#include <QtCore/QProcess>
#include <QtCore/QSet>
#include <QtCore/QStandardPaths>
#include <QtCore/QTextStream>

bool loginbrowser::isCallbackUrl(const QString &argument)
{
    return argument.startsWith(QString(CALLBACK_SCHEME) + ":", Qt::CaseInsensitive);
}

QString loginbrowser::preloginDefaultBrowser(PreloginTarget target, bool externalBrowser)
{
    if (externalBrowser) {
        return "1";
    }
    return target == PreloginTarget::Portal ? "-10" : "0";
}

QList<loginbrowser::Browser> loginbrowser::installedBrowsers(const QStringList &dirs, const QStringList &desktops)
{
    const auto shownIn = [&desktops](const QString &list) {
        for (const auto &desktop : list.split(';', Qt::SkipEmptyParts)) {
            if (desktops.contains(desktop, Qt::CaseInsensitive)) {
                return true;
            }
        }
        return false;
    };
    QList<Browser> browsers;
    QSet<QString> names;
    QSet<QString> desktopIds;

    for (const auto &dir : dirs) {
        QDirIterator it(dir, {"*.desktop"}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const auto path = it.next();
            // The first directory holding a desktop file ID wins (XDG order: the user's
            // own entries before the system ones), even when that entry is hidden.
            const auto desktopId = QDir(dir).relativeFilePath(path).replace('/', '-');
            if (desktopIds.contains(desktopId)) {
                continue;
            }
            desktopIds.insert(desktopId);

            QFile file(path);
            if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
                continue;
            }

            QString name;
            QString exec;
            QString tryExec;
            QString mimeType;
            QString onlyShowIn;
            QString notShowIn;
            bool noDisplay = false;
            bool inDesktopEntry = false;
            QTextStream stream(&file);
            while (!stream.atEnd()) {
                const auto line = stream.readLine().trimmed();
                if (line.startsWith('[') && line.endsWith(']')) {
                    inDesktopEntry = line == "[Desktop Entry]";
                    continue;
                }
                if (!inDesktopEntry) {
                    continue;
                }

                const auto separator = line.indexOf('=');
                if (separator < 0) {
                    continue;
                }
                const auto key = line.left(separator).trimmed();
                const auto value = line.mid(separator + 1).trimmed();
                if (key == "Name") {
                    name = value;
                } else if (key == "Exec") {
                    exec = value;
                } else if (key == "TryExec") {
                    tryExec = value;
                } else if (key == "MimeType") {
                    mimeType = value;
                } else if (key == "NoDisplay" || key == "Hidden") {
                    noDisplay = noDisplay || value.compare("true", Qt::CaseInsensitive) == 0;
                } else if (key == "OnlyShowIn") {
                    onlyShowIn = value;
                } else if (key == "NotShowIn") {
                    notShowIn = value;
                }
            }

            // Snap ships a second Chromium entry with OnlyShowIn=UbuntuFrame and Exec=/usr/bin/false
            if ((!onlyShowIn.isEmpty() && !shownIn(onlyShowIn)) || shownIn(notShowIn)) {
                continue;
            }
            if (!name.isEmpty() && !exec.isEmpty() && !noDisplay
                    && (tryExec.isEmpty() || !QStandardPaths::findExecutable(tryExec).isEmpty())
                    && mimeType.split(';', Qt::SkipEmptyParts).contains("x-scheme-handler/https")
                    && !names.contains(name)) {
                names.insert(name);
                browsers.append({name, exec});
            }
        }
    }

    return browsers;
}

QStringList loginbrowser::launchArguments(const QString &exec, const QString &url)
{
    QStringList arguments;
    bool urlPlaced = false;
    for (auto argument : QProcess::splitCommand(exec)) {
        QString expanded;
        for (qsizetype i = 0; i < argument.size(); ++i) {
            if (argument[i] == '%' && i + 1 < argument.size()) {
                const auto fieldCode = argument[++i];
                if (fieldCode == 'u' || fieldCode == 'U' || fieldCode == 'f' || fieldCode == 'F') {
                    expanded += url;
                    urlPlaced = true;
                } else if (fieldCode == '%') {
                    expanded += '%';
                }
            } else {
                expanded += argument[i];
            }
        }
        if (!expanded.isEmpty()) {
            arguments.append(expanded);
        }
    }
    // An Exec line without a URL field code would start the browser without the login page.
    if (!urlPlaced && !arguments.isEmpty()) {
        arguments.append(url);
    }
    return arguments;
}

bool loginbrowser::startBrowser(const QString &exec, const QString &url)
{
    auto arguments = launchArguments(exec, url);
    return !arguments.isEmpty() && QProcess::startDetached(arguments.takeFirst(), arguments);
}
