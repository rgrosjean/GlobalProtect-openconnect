#include "loginbrowser.h"

#include <QtCore/QDirIterator>
#include <QtCore/QFile>
#include <QtCore/QProcess>
#include <QtCore/QSet>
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

QList<loginbrowser::Browser> loginbrowser::installedBrowsers(const QStringList &dirs)
{
    QList<Browser> browsers;
    QSet<QString> names;

    for (const auto &dir : dirs) {
        QDirIterator it(dir, {"*.desktop"}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            QFile file(it.next());
            if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
                continue;
            }

            QString name;
            QString exec;
            QString mimeType;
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
                } else if (key == "MimeType") {
                    mimeType = value;
                } else if (key == "NoDisplay") {
                    noDisplay = value.compare("true", Qt::CaseInsensitive) == 0;
                }
            }

            if (!name.isEmpty() && !exec.isEmpty() && !noDisplay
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
    for (auto argument : QProcess::splitCommand(exec)) {
        QString expanded;
        for (qsizetype i = 0; i < argument.size(); ++i) {
            if (argument[i] == '%' && i + 1 < argument.size()) {
                const auto fieldCode = argument[++i];
                if (fieldCode == 'u' || fieldCode == 'U' || fieldCode == 'f' || fieldCode == 'F') {
                    expanded += url;
                }
            } else {
                expanded += argument[i];
            }
        }
        if (!expanded.isEmpty()) {
            arguments.append(expanded);
        }
    }
    return arguments;
}
