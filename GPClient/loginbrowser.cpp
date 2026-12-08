#include "loginbrowser.h"

bool loginbrowser::isCallbackUrl(const QString &argument)
{
    return argument.startsWith(QString(CALLBACK_SCHEME) + ":", Qt::CaseInsensitive);
}
