#ifndef SETTINGSDIALOG_H
#define SETTINGSDIALOG_H

#include <QtWidgets/QDialog>

namespace Ui {
class SettingsDialog;
}

class SettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SettingsDialog(QWidget *parent = nullptr);
    ~SettingsDialog();

    void setClientos(QString clientos);
    QString clientos();

    void setOsVersion(QString osVersion);
    QString osVersion();

    void setExternalBrowser(bool externalBrowser);
    bool externalBrowser();
    void setBrowserCommand(QString command);
    QString browserCommand();

private:
    Ui::SettingsDialog *ui;
};

#endif // SETTINGSDIALOG_H
