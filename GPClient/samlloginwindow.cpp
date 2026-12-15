#include <QtCore/QUrlQuery>
#include <QtCore/QProcess>
#include <QtGui/QDesktopServices>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>
#include <QtWebEngineCore/QWebEngineProfile>
#include <QtWebEngineWidgets/QWebEngineView>
#include <QWebEngineCookieStore>
#include <plog/Log.h>

#include "samlloginwindow.h"
#include "gpcallbackhandler.h"
#include "gphelper.h"
#include "loginpageserver.h"

SAMLLoginWindow::SAMLLoginWindow(Browser browser, QWidget *parent)
    : QDialog(parent)
    , browser(browser)
    , webView(browser == Browser::Embedded ? new EnhancedWebView(this) : nullptr)
{
    setWindowTitle("GlobalProtect Login");
    setModal(true);
    connect(GPCallbackHandler::instance(), &GPCallbackHandler::callbackReceived, this, &SAMLLoginWindow::onCallbackReceived);

    if (browser == Browser::External) {
        setUpExternalBrowserWait();
        return;
    }

    resize(700, 760);

    QVBoxLayout *verticalLayout = new QVBoxLayout(this);
    webView->setUrl(QUrl("about:blank"));
    webView->setAttribute(Qt::WA_DeleteOnClose);
    verticalLayout->addWidget(webView);

    webView->initialize();
    connect(webView, &EnhancedWebView::responseReceived, this, &SAMLLoginWindow::onResponseReceived);
    connect(webView, &EnhancedWebView::loadFinished, this, &SAMLLoginWindow::onLoadFinished);

    // Show the login window automatically when exceeds the MAX_WAIT_TIME
    QTimer::singleShot(MAX_WAIT_TIME, this, [this]() {
        if (failed) {
            return;
        }
        LOGI << "MAX_WAIT_TIME exceeded, display the login window.";
        this->show();
    });
}

SAMLLoginWindow::~SAMLLoginWindow()
{
    // Destroying the page runs pending toHtml() callbacks with an empty result.
    // Delete the view while this window is still whole and tell handleHtml() to
    // ignore them, otherwise it would show() a half-destroyed dialog.
    // webView is null if the view has already closed and deleted itself.
    destroying = true;
    delete webView.data();
}

void SAMLLoginWindow::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    emit shown();
}

void SAMLLoginWindow::closeEvent(QCloseEvent *event)
{
    event->accept();
    reject();
}

void SAMLLoginWindow::setUpExternalBrowserWait()
{
    auto *layout = new QVBoxLayout(this);
    layout->setSpacing(14);
    layout->setContentsMargins(20, 20, 20, 16);

    auto *message = new QLabel("Finish signing in in your browser.", this);
    message->setWordWrap(true);
    layout->addWidget(message);

    auto *buttons = new QDialogButtonBox(this);
    auto *openAgain = buttons->addButton("Open again", QDialogButtonBox::ActionRole);
    buttons->addButton(QDialogButtonBox::Cancel);
    layout->addWidget(buttons);

    connect(openAgain, &QPushButton::clicked, this, &SAMLLoginWindow::openExternalLoginUrl);
    connect(buttons, &QDialogButtonBox::rejected, this, &SAMLLoginWindow::reject);
}

// No timeout: a password reset or an MFA prompt in the External Browser can take
// long. The user ends the wait with Cancel.
void SAMLLoginWindow::loginInExternalBrowser(const QString &samlMethod, const QString &samlRequest)
{
    if (samlMethod == "POST") {
        // A form that posts itself to the identity provider: the External Browser
        // loads it from 127.0.0.1, as long as this window waits.
        auto *pageServer = new LoginPageServer(this);
        externalLoginUrl = pageServer->serve(samlRequest.toUtf8());
        if (externalLoginUrl.isEmpty()) {
            LOGE << "Could not open a local port to hand the login page to the External Browser";
            failed = true;
            emit fail("ERR001", "Could not hand the login page to the browser.");
            return;
        }
    } else {
        externalLoginUrl = QUrl(samlRequest);
    }
    openExternalLoginUrl();
    show();
}

void SAMLLoginWindow::openExternalLoginUrl()
{
    // The login URL carries no secret, but the SAML request can be long
    LOGI << "Opening the login page in the External Browser: " << externalLoginUrl.toString().left(200);
    const auto command = gpclient::helper::settings::get(loginbrowser::COMMAND_KEY).toString();
    if (!command.isEmpty()) {
        auto arguments = loginbrowser::launchArguments(command, externalLoginUrl.toString());
        if (!arguments.isEmpty() && QProcess::startDetached(arguments.takeFirst(), arguments)) {
            return;
        }
        LOGE << "Could not start the configured browser";
    }
    if (!QDesktopServices::openUrl(externalLoginUrl)) {
        LOGE << "The desktop could not open the browser";
    }
}

// A callback already queued when the user cancels must not finish the login.
void SAMLLoginWindow::reject()
{
    disconnect(GPCallbackHandler::instance(), nullptr, this, nullptr);
    QDialog::reject();
}

void SAMLLoginWindow::login(const QString samlMethod, const QString samlRequest, const QString preloginUrl)
{
    if (samlMethod != "POST" && samlMethod != "REDIRECT") {
        LOGE << "Unknown saml-auth-method expected POST or REDIRECT, got " << samlMethod;
        failed = true;
        emit fail("ERR001", "Unknown saml-auth-method, got " + samlMethod);
        return;
    }

    if (browser == Browser::External) {
        loginInExternalBrowser(samlMethod, samlRequest);
        return;
    }

    if (!webView) {
        LOGE << "The SAML login page was closed, cannot log in";
        failed = true;
        emit fail("ERR002", "The login page was closed, please try again.");
        return;
    }

    webView->page()->profile()->cookieStore()->deleteSessionCookies();

    if (samlMethod == "POST") {
        webView->setHtml(samlRequest, preloginUrl);
    } else {
        LOGI << "Redirect to " << samlRequest;
        webView->load(samlRequest);
    }
}

void SAMLLoginWindow::onResponseReceived(QJsonObject params)
{
    const auto type = params.value("type").toString();
    // Skip non-document response
    if (type != "Document") {
        return;
    }

    auto response = params.value("response").toObject();
    auto headers = response.value("headers").toObject();

    LOGI << "Trying to receive authentication cookie from " << response.value("url").toString();

    const auto username = headers.value("saml-username").toString();
    const auto preloginCookie = headers.value("prelogin-cookie").toString();
    const auto userAuthCookie = headers.value("portal-userauthcookie").toString();

    this->checkSamlResult(username, preloginCookie, userAuthCookie);
}

void SAMLLoginWindow::onCallbackReceived(const QUrl &url)
{
    if (done || failed) {
        return;
    }

    // Formats (see yuezk/GlobalProtect-openconnect 2.x, crates/gpapi/src/auth.rs):
    //   globalprotectcallback:cas-as=1&un=<user>&token=<token>      (CAS)
    //   globalprotectcallback:<base64 encoded SAML result HTML>
    QString data = QString::fromUtf8(url.toEncoded());
    data.remove(0, QString(GPCallbackHandler::SCHEME).length() + 1);
    while (data.startsWith('/')) {
        data.remove(0, 1);
    }

    if (data.startsWith("cas-as")) {
        LOGI << "Got the CAS authentication data";
        // Some clients encode the whole string ("cas-as%3D1%26un%3D..."): undo that
        // outer layer only, then let QUrlQuery decode each value exactly once.
        if (data.startsWith("cas-as%3D", Qt::CaseInsensitive)) {
            data = QUrl::fromPercentEncoding(data.toUtf8());
        }
        const QUrlQuery query(data);
        const auto username = query.queryItemValue("un", QUrl::FullyDecoded);
        const auto token = query.queryItemValue("token", QUrl::FullyDecoded);
        checkSamlResult(username, "", "", token);
        return;
    }

    const auto html = QString::fromUtf8(QByteArray::fromBase64(QUrl::fromPercentEncoding(data.toUtf8()).toUtf8()));
    if (parseTag("saml-auth-status", html) == "1") {
        checkSamlResult(parseTag("saml-username", html), parseTag("prelogin-cookie", html), parseTag("portal-userauthcookie", html));
    } else {
        LOGE << "Unexpected " << GPCallbackHandler::SCHEME << " data, authentication failed";
        failed = true;
        emit fail("ERR002", "Authentication failed, please try again.");
    }
}

void SAMLLoginWindow::checkSamlResult(QString username, QString preloginCookie, QString userAuthCookie, QString token)
{
    if (done) {
        return;
    }

    LOGI << "Checking the authentication result...";

    if (!username.isEmpty()) {
        samlResult.insert("username", username);
    }

    if (!preloginCookie.isEmpty()) {
        samlResult.insert("preloginCookie", preloginCookie);
    }

    if (!userAuthCookie.isEmpty()) {
        samlResult.insert("userAuthCookie", userAuthCookie);
    }

    if (!token.isEmpty()) {
        samlResult.insert("token", token);
    }

    // Check the SAML result
    if (samlResult.contains("username")
            && (samlResult.contains("preloginCookie") || samlResult.contains("userAuthCookie") || samlResult.contains("token"))) {
        LOGI << "Got the SAML authentication information successfully. "
             << "username: " << samlResult.value("username")
             << ", preloginCookie: " << gpclient::helper::redact(samlResult.value("preloginCookie"))
             << ", userAuthCookie: " << gpclient::helper::redact(samlResult.value("userAuthCookie"))
             << ", token: " << gpclient::helper::redact(samlResult.value("token"));

        done = true;
        emit success(samlResult);
        accept();
    }
}

void SAMLLoginWindow::onLoadFinished()
{
    if (!webView) {
        return;
    }

    LOGI << "Load finished " << webView->page()->url().toString();
    webView->page()->toHtml([this] (const QString &html) { this->handleHtml(html); });
}

void SAMLLoginWindow::handleHtml(const QString &html)
{
    // An empty result is no answer (see CODING_STANDARDS.md), not a page to show.
    if (destroying || done || failed || html.isEmpty()) {
        return;
    }

    // try to check the html body and extract from there
    const auto samlAuthStatus = parseTag("saml-auth-status", html);

    if (samlAuthStatus == "1") {
        const auto preloginCookie = parseTag("prelogin-cookie", html);
        const auto username = parseTag("saml-username", html);
        const auto userAuthCookie = parseTag("portal-userauthcookie", html);

        checkSamlResult(username, preloginCookie, userAuthCookie);
    } else if (samlAuthStatus == "-1") {
        LOGI << "SAML authentication failed...";
        failed = true;
        emit fail("ERR002", "Authentication failed, please try again.");
    } else {
        show();
    }
}

QString SAMLLoginWindow::parseTag(const QString &tag, const QString &html) {
    const QRegularExpression expression(QString("<%1>(.*)</%1>").arg(tag));
    return expression.match(html).captured(1);
}
