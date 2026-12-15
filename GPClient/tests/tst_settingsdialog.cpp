// Tests for the browser choice of the Settings dialog: the default browser and another
// installed browser exclude each other, and a saved browser that is no longer installed
// is not replaced by another one.

#include <QtCore/QFile>
#include <QtCore/QTemporaryDir>
#include <QtTest/QTest>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>

#include "settingsdialog.h"

class TestSettingsDialog : public QObject
{
    Q_OBJECT

    QTemporaryDir dataHome;

private slots:
    void initTestCase()
    {
        QVERIFY(dataHome.isValid());
        QVERIFY(QDir(dataHome.path()).mkpath("applications"));
        QFile file(dataHome.filePath("applications/chromium.desktop"));
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
        file.write("[Desktop Entry]\nName=Chromium\nExec=chromium %U\nMimeType=x-scheme-handler/https;\n");
        file.close();
        // The dialog lists the browsers of these directories only
        qputenv("XDG_DATA_HOME", dataHome.path().toUtf8());
        qputenv("XDG_DATA_DIRS", dataHome.filePath("none").toUtf8());
    }

    void savedBrowserIsSelected()
    {
        SettingsDialog dialog;
        dialog.setExternalBrowser(true);
        dialog.setBrowserCommand("chromium %U");

        QCOMPARE(dialog.browserCommand(), QString("chromium %U"));
        QVERIFY(dialog.externalBrowser());
        QVERIFY(!dialog.findChild<QCheckBox *>("externalBrowserInput")->isChecked());
    }

    void missingSavedBrowserFallsBackToTheDefaultBrowser()
    {
        SettingsDialog dialog;
        dialog.setExternalBrowser(true);
        dialog.setBrowserCommand("uninstalled-browser %u");

        QCOMPARE(dialog.browserCommand(), QString());
        QVERIFY(dialog.findChild<QCheckBox *>("externalBrowserInput")->isChecked());
    }

    void defaultAndOtherBrowserExcludeEachOther()
    {
        SettingsDialog dialog;
        auto *defaultBrowser = dialog.findChild<QCheckBox *>("externalBrowserInput");
        auto *otherBrowser = dialog.findChild<QCheckBox *>("otherBrowserInput");

        otherBrowser->setChecked(true);
        defaultBrowser->setChecked(true);
        QVERIFY(!otherBrowser->isChecked());
        QCOMPARE(dialog.browserCommand(), QString());

        otherBrowser->setChecked(true);
        QVERIFY(!defaultBrowser->isChecked());
        QCOMPARE(dialog.browserCommand(), QString("chromium %U"));
    }
};

QTEST_MAIN(TestSettingsDialog)
#include "tst_settingsdialog.moc"
