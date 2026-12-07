// Tests that /etc/gpservice/gp.conf sections named after real Gateway addresses are
// found. Prisma Access Gateway names such as
// germany-central-example1.gp0123456789.gw.gpcloudservice.com are longer than the
// 49 characters the bundled inih kept of a section name, so their settings were
// silently ignored.

#include <QtTest/QTest>

#include <string>

#include "INIReader.h"

class TestIniReader : public QObject
{
    Q_OBJECT

private slots:
    void readsKeyOfLongSection()
    {
        const std::string gateway = "germany-central-example1.gp0123456789.gw.gpcloudservice.com";
        const std::string conf = "[*]\n"
                                 "openconnect-args=--interface=gpd0\n"
                                 "\n"
                                 "[" + gateway + "]\n"
                                 "dns-domains=example.com\n";

        INIReader reader(conf.c_str(), conf.size());

        QCOMPARE(reader.ParseError(), 0);
        QCOMPARE(reader.Get(gateway, "dns-domains", ""), std::string("example.com"));
        QCOMPARE(reader.Get("*", "openconnect-args", ""), std::string("--interface=gpd0"));
    }
};

QTEST_APPLESS_MAIN(TestIniReader)
#include "tst_inireader.moc"
