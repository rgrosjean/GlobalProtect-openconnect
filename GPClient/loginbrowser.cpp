#include "loginbrowser.h"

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
