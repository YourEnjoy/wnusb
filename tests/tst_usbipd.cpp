#include "FakeRunner.h"
#include "UsbipdClient.h"

#include <QtTest>

using namespace wnusb;
using wnusb::test::FakeRunner;

// Shape of `usbipd state` for usbipd-win v5.3.0 (System.Text.Json, PascalCase, indented).
static const char *kState = R"JSON({
  "Devices": [
    { "BusId": "1-2", "ClientIPAddress": null, "Description": "USB-SERIAL CH340 (COM3)",
      "InstanceId": "USB\\VID_1A86&PID_7523\\5&2A1B3C4D&0&2", "IsForced": false, "PersistedGuid": null, "StubInstanceId": null },
    { "BusId": "1-4", "ClientIPAddress": "192.168.1.20", "Description": "USB Input Device",
      "InstanceId": "USB\\VID_046D&PID_C52B\\5&2A1B3C4D&0&4", "IsForced": false,
      "PersistedGuid": "11111111-2222-3333-4444-555555555555", "StubInstanceId": "USB\\VID_80EE&PID_CAFE\\6&1&0&4" },
    { "BusId": "1-5", "ClientIPAddress": null, "Description": "USB Mass Storage Device",
      "InstanceId": "USB\\VID_0781&PID_5567\\4C530001", "IsForced": true,
      "PersistedGuid": "aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee", "StubInstanceId": null },
    { "BusId": null, "ClientIPAddress": null, "Description": "Unplugged thing",
      "InstanceId": "USB\\VID_1234&PID_ABCD\\x", "IsForced": false,
      "PersistedGuid": "99999999-bbbb-cccc-dddd-eeeeeeeeeeee", "StubInstanceId": null },
    { "BusId": "IncompatibleHub", "ClientIPAddress": null, "Description": "Weird hub",
      "InstanceId": "USB\\ROOT_HUB30\\1", "IsForced": false, "PersistedGuid": null, "StubInstanceId": null }
  ]
})JSON";

class TstUsbipd : public QObject {
    Q_OBJECT
private slots:
    void parseState() {
        const auto r = UsbipdClient::parseState(QString::fromLatin1(kState));
        QVERIFY2(r.ok, qPrintable(r.error));
        QStringList got;
        for (const auto &d : r.value) got << d.busId + '|' + d.vidPid + '|' + d.state() + '|' + d.clientIp;
        const QStringList want{"1-2|1a86:7523|Not shared|", "1-4|046d:c52b|Attached|192.168.1.20", "1-5|0781:5567|Shared (forced)|",
                               "|1234:abcd|Shared (unplugged)|", "IncompatibleHub||Incompatible hub|"};
        QCOMPARE(got, want);
        QVERIFY(r.value[0].bindable());
        QVERIFY(!r.value[3].connected());
        QVERIFY(!r.value[4].bindable());
    }
    void parseStateErrors() {
        for (const char *in : {"", "not json", "[]", "{}"}) QVERIFY(!UsbipdClient::parseState(QString::fromLatin1(in)).ok);
    }
    void commandLines_data() {
        QTest::addColumn<int>("which");
        QTest::addColumn<QString>("want");
        QTest::newRow("state") << 0 << "state";
        QTest::newRow("bind") << 1 << "bind --busid 1-2";
        QTest::newRow("bind force") << 2 << "bind --busid 1-2 --force";
        QTest::newRow("unbind") << 3 << "unbind --busid 3-1.4";
        QTest::newRow("unbind all") << 4 << "unbind --all";
        QTest::newRow("version") << 5 << "--help";
    }
    void commandLines() {
        QFETCH(int, which);
        QFETCH(QString, want);
        FakeRunner m;
        m.reply(QStringLiteral("state"), QString::fromLatin1(kState));
        UsbipdClient c(m, QStringLiteral("usbipd"));
        bool called = false;
        const auto ok = [&](const Outcome &r) { called = true; QVERIFY2(r.ok, qPrintable(r.error)); };
        switch (which) {
        case 0: c.list([&](const Result<QList<UsbDevice>> &r) { called = true; QVERIFY(r.ok); QCOMPARE(r.value.size(), 5); }); break;
        case 1: c.bind(QStringLiteral("1-2"), false, ok); break;
        case 2: c.bind(QStringLiteral("1-2"), true, ok); break;
        case 3: c.unbind(QStringLiteral("3-1.4"), ok); break;
        case 4: c.unbindAll(ok); break;
        case 5: c.version([&](const Result<QString> &r) { called = true; QVERIFY(r.ok); }); break;
        }
        QVERIFY(called);
        QCOMPARE(m.keys(), QStringList{want});
    }
    void versionFirstLine() {
        FakeRunner m;
        m.reply(QStringLiteral("--help"), QStringLiteral("usbipd-win 5.3.0\r\nUsage: ...\r\n"));
        QString v;
        UsbipdClient(m, QStringLiteral("usbipd")).version([&](const Result<QString> &r) { v = r.value; });
        QCOMPARE(v, QStringLiteral("usbipd-win 5.3.0"));
    }
    void rejectsOptionLikeInput() {
        FakeRunner m;
        UsbipdClient c(m, QStringLiteral("usbipd"));
        for (const char *bad : {"--all", "1-2 --force", "", "1_2", "-1-2"}) {
            int failures = 0;
            c.bind(QString::fromLatin1(bad), false, [&](const Outcome &r) { failures += !r.ok; });
            c.unbind(QString::fromLatin1(bad), [&](const Outcome &r) { failures += !r.ok; });
            QCOMPARE(failures, 2);
        }
        QVERIFY(m.calls.isEmpty());
    }
    void accessDeniedIsExplained() {
        FakeRunner m;
        m.reply(QStringLiteral("bind --busid 1-2"), QString(), 3, QStringLiteral("usbipd: error: Access denied; this operation requires administrator privileges."));
        Outcome got;
        UsbipdClient(m, QStringLiteral("usbipd")).bind(QStringLiteral("1-2"), false, [&](const Outcome &r) { got = r; });
        QVERIFY(!got.ok);
        QVERIFY(got.error.contains(QStringLiteral("Access denied")));
        QVERIFY(got.error.contains(QStringLiteral("administrator")));
    }
    void missingToolIsExplained() {
        FakeRunner m;
        m.replyNotStarted(QStringLiteral("state"), QStringLiteral("No such file"));
        Result<QList<UsbDevice>> got;
        UsbipdClient(m, QStringLiteral("usbipd")).list([&](const Result<QList<UsbDevice>> &r) { got = r; });
        QVERIFY(!got.ok);
        QVERIFY(got.error.contains(QStringLiteral("installed")));
    }
    void serviceCheck() {
        FakeRunner m;
        m.reply(QStringLiteral("query usbipd"), QStringLiteral("SERVICE_NAME: usbipd\r\n        STATE              : 4  RUNNING\r\n"));
        bool running = false;
        UsbipdClient(m, QStringLiteral("usbipd")).serviceRunning([&](const Result<bool> &r) { running = r.ok && r.value; });
        QVERIFY(running);
        QCOMPARE(m.calls[0].program, QStringLiteral("sc.exe"));
    }
};

QTEST_APPLESS_MAIN(TstUsbipd)
#include "tst_usbipd.moc"
