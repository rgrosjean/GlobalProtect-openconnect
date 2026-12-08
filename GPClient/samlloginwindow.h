#ifndef SAMLLOGINWINDOW_H
#define SAMLLOGINWINDOW_H

#include <QtCore/QMap>
#include <QtCore/QPointer>
#include <QtGui/QCloseEvent>
#include <QtWidgets/QDialog>

#include "enhancedwebview.h"

class SAMLLoginWindow : public QDialog
{
    Q_OBJECT

public:
    explicit SAMLLoginWindow(QWidget *parent = nullptr);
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

    bool failed { false };
    bool done { false };
    bool destroying { false };
    // Null once the view has closed itself (it has Qt::WA_DeleteOnClose)
    QPointer<EnhancedWebView> webView;
    QMap<QString, QString> samlResult;

    void closeEvent(QCloseEvent *event);
    void showEvent(QShowEvent *event) override;
    void handleHtml(const QString &html);

    static QString parseTag(const QString &tag, const QString &html);
};

#endif // SAMLLOGINWINDOW_H
