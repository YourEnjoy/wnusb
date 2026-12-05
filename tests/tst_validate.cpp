#include "Validate.h"

#include <QtTest>

using namespace wnusb;

class TstValidate : public QObject {
    Q_OBJECT
private slots:
    void busId_data() {
        QTest::addColumn<QString>("in");
        QTest::addColumn<bool>("valid");
        for (const char *ok : {"1-2", "10-3", "3-1.4", "3-1.4.2"}) QTest::newRow(ok) << QString::fromLatin1(ok) << true;
        for (const char *bad : {"", "1", "-1-2", "1-2-3", "a-b", "1-2 ", "1-2;x", "--all", "1-", "123456-1"})
            QTest::newRow(qPrintable(QStringLiteral("bad:") + QString::fromLatin1(bad))) << QString::fromLatin1(bad) << false;
    }
    void busId() {
        QFETCH(QString, in);
        QFETCH(bool, valid);
        QCOMPARE(validate::busId(in).isEmpty(), valid);
    }
    void host_data() {
        QTest::addColumn<QString>("in");
        QTest::addColumn<bool>("valid");
        for (const char *ok : {"192.168.1.10", "pc-server", "pc.example.com", "::1", "fe80::1", "a"}) QTest::newRow(ok) << QString::fromLatin1(ok) << true;
        for (const char *bad : {"", "-r", "--remote", "a b", "host;rm", "-", "a_b", ".x"})
            QTest::newRow(qPrintable(QStringLiteral("bad:") + QString::fromLatin1(bad))) << QString::fromLatin1(bad) << false;
    }
    void host() {
        QFETCH(QString, in);
        QFETCH(bool, valid);
        QCOMPARE(validate::host(in).isEmpty(), valid);
    }
    void vidPid() {
        QVERIFY(validate::vidPid(QStringLiteral("1a86:7523")).isEmpty());
        QVERIFY(validate::vidPid(QStringLiteral("1A86:7523")).isEmpty());
        for (const char *bad : {"", "1a86", "1a86:75", "--force", "zzzz:0000"}) QVERIFY(!validate::vidPid(QString::fromLatin1(bad)).isEmpty());
    }
    void ports() {
        QVERIFY(validate::tcpPort(3240).isEmpty());
        QVERIFY(!validate::tcpPort(1023).isEmpty());
        QVERIFY(!validate::tcpPort(65536).isEmpty());
        QVERIFY(validate::hubPort(1).isEmpty());
        QVERIFY(validate::hubPort(255).isEmpty());
        QVERIFY(!validate::hubPort(0).isEmpty());
        QVERIFY(!validate::hubPort(256).isEmpty());
    }
};

QTEST_APPLESS_MAIN(TstValidate)
#include "tst_validate.moc"
