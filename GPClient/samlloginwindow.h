#ifndef SAMLLOGINWINDOW_H
#define SAMLLOGINWINDOW_H

#include <QtCore/QMap>
#include <QtCore/QPointer>
#include <QtCore/QTemporaryFile>
#include <QtCore/QUrl>
#include <QtGui/QCloseEvent>
#include <QtWidgets/QDialog>

#include "enhancedwebview.h"

class SAMLLoginWindow : public QDialog
{
    Q_OBJECT

public:
    // Embedded: the login runs in the embedded browser of this window.
    // External: it runs in the External Browser; the window only waits for the
    // globalprotectcallback URL, with Open again and Cancel.
    enum class Browser { Embedded, External };

    explicit SAMLLoginWindow(Browser browser = Browser::Embedded, QWidget *parent = nullptr);
    ~SAMLLoginWindow();

    void login(const QString samlMethod, const QString samlRequest, const QString preloginUrl);

signals:
    void success(QMap<QString, QString> samlResult);
    void fail(const QString code, const QString msg);
    // The window is shown: the login needs the user. A login the identity provider
    // completes by itself never shows it.
    void shown();

private slots:
    void onResponseReceived(QJsonObject params);
    void onLoadFinished();
    void checkSamlResult(QString username, QString preloginCookie, QString userAuthCookie, QString token = "");
    void onCallbackReceived(const QUrl &url);

private:
    static const auto MAX_WAIT_TIME { 10 * 1000 };

    const Browser browser;
    // The page the External Browser opens, and the file holding it for a POST login
    QUrl externalLoginUrl;
    QTemporaryFile *externalLoginPage { nullptr };

    bool failed { false };
    bool done { false };
    bool destroying { false };
    // Null once the view has closed itself (it has Qt::WA_DeleteOnClose)
    QPointer<EnhancedWebView> webView;
    QMap<QString, QString> samlResult;

    void closeEvent(QCloseEvent *event);
    void showEvent(QShowEvent *event) override;
    void handleHtml(const QString &html);
    void setUpExternalBrowserWait();
    void loginInExternalBrowser(const QString &samlMethod, const QString &samlRequest);
    void openExternalLoginUrl();

    static QString parseTag(const QString &tag, const QString &html);
};

#endif // SAMLLOGINWINDOW_H
