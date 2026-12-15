#include "settingsdialog.h"
#include "ui_settingsdialog.h"
#include "clientos.h"
#include "loginbrowser.h"

#include <QtCore/QStandardPaths>
#include <QtWidgets/QCheckBox>

SettingsDialog::SettingsDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::SettingsDialog)
{
    ui->setupUi(this);
    ui->clientosInput->addItems(clientOsOptions());

    const auto browsers = loginbrowser::installedBrowsers(
        QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation),
        qEnvironmentVariable("XDG_CURRENT_DESKTOP").split(':', Qt::SkipEmptyParts));
    for (const auto &browser : browsers) {
        ui->otherBrowserCombo->addItem(browser.name, browser.exec);
    }
    ui->otherBrowserInput->setEnabled(!browsers.isEmpty());
    ui->otherBrowserCombo->setEnabled(false);

    connect(ui->externalBrowserInput, &QCheckBox::toggled, this, [this](bool checked) {
        if (checked) {
            ui->otherBrowserInput->setChecked(false);
        }
    });
    connect(ui->otherBrowserInput, &QCheckBox::toggled, this, [this](bool checked) {
        ui->otherBrowserCombo->setEnabled(checked);
        if (checked) {
            ui->externalBrowserInput->setChecked(false);
        }
    });
}

SettingsDialog::~SettingsDialog()
{
    delete ui;
}

void SettingsDialog::setClientos(QString clientos)
{
    ui->clientosInput->setCurrentIndex(clientOsIndex(clientos));
}

QString SettingsDialog::clientos()
{
    return ui->clientosInput->currentText();
}

void SettingsDialog::setOsVersion(QString osVersion) {
    ui->osVersionInput->setText(osVersion);
}

QString SettingsDialog::osVersion() {
    return ui->osVersionInput->text();
}

void SettingsDialog::setExternalBrowser(bool externalBrowser)
{
    ui->externalBrowserInput->setChecked(externalBrowser);
}

bool SettingsDialog::externalBrowser()
{
    return ui->externalBrowserInput->isChecked() || ui->otherBrowserInput->isChecked();
}

void SettingsDialog::setBrowserCommand(QString command)
{
    if (command.isEmpty() || ui->otherBrowserCombo->count() == 0) {
        ui->otherBrowserInput->setChecked(false);
        return;
    }

    // A saved browser no longer installed is not replaced by another one: the option
    // stays unchecked, and the login uses the default browser.
    const auto index = ui->otherBrowserCombo->findData(command);
    if (index < 0) {
        ui->otherBrowserInput->setChecked(false);
        return;
    }
    ui->otherBrowserCombo->setCurrentIndex(index);
    ui->otherBrowserInput->setChecked(true);
}

QString SettingsDialog::browserCommand()
{
    return ui->otherBrowserInput->isChecked() ? ui->otherBrowserCombo->currentData().toString() : QString();
}
