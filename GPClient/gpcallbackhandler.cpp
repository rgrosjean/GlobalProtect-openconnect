#include <QtWebEngineCore/QWebEngineProfile>
#include <QtWebEngineCore/QWebEngineUrlRequestJob>
#include <QtWebEngineCore/QWebEngineUrlScheme>
#include <plog/Log.h>

#include "gpcallbackhandler.h"
#include "gphelper.h"

GPCallbackHandler::GPCallbackHandler(QObject *parent) : QWebEngineUrlSchemeHandler(parent)
{
}

GPCallbackHandler *GPCallbackHandler::instance()
{
    static auto *handler = new GPCallbackHandler;
    return handler;
}

void GPCallbackHandler::registerScheme()
{
    QWebEngineUrlScheme scheme(SCHEME);
    scheme.setSyntax(QWebEngineUrlScheme::Syntax::Path);
    scheme.setFlags(QWebEngineUrlScheme::LocalAccessAllowed | QWebEngineUrlScheme::CorsEnabled);
    QWebEngineUrlScheme::registerScheme(scheme);
}

void GPCallbackHandler::install()
{
    gpclient::helper::webProfile()->installUrlSchemeHandler(SCHEME, instance());
}

void GPCallbackHandler::requestStarted(QWebEngineUrlRequestJob *job)
{
    notify(job->requestUrl());
    job->fail(QWebEngineUrlRequestJob::RequestAborted);
}

bool GPCallbackHandler::notify(const QUrl &url)
{
    LOGI << "Received the " << SCHEME << " URL " << gpclient::helper::redact(url.toString());

    // A login that waits for the result listens to callbackReceived. Without one, the
    // URL is stale or crafted: it never starts a Connect.
    if (!isSignalConnected(QMetaMethod::fromSignal(&GPCallbackHandler::callbackReceived))) {
        LOGI << "No login is waiting, ignoring the " << SCHEME << " URL";
        return false;
    }
    emit callbackReceived(url);
    return true;
}
