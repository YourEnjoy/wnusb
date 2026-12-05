#include "FakeRunner.h"
#include "UsbipClient.h"

#include <QtTest>

using namespace wnusb;
using wnusb::test::FakeRunner;

// Output shape produced by usbip-win2 v.0.9.7.7 list.cpp / port.cpp.
static const QString kList = QStringLiteral(
    "Exportable USB devices\r\n"
    "======================\r\n"
    "    1-2     : QinHeng Electronics : CH340 serial converter (1a86:7523)\r\n"
    "            : USB\\VID_1A86&PID_7523\\5&2A1B3C4D&0&2\r\n"
    "            : (Defined at Interface level) (00/00/00)\r\n"
    "            :  0 - Vendor Specific Class/Vendor Specific Subclass/Vendor Specific Protocol (ff/01/02)\r\n"
    "\r\n"
    "    1-4     : Logitech, Inc. : unknown product (046d:c52b)\r\n"
    "            : USB\\VID_046D&PID_C52B\\x\r\n"
    "            : (Defined at Interface level) (00/00/00)\r\n"
    "\r\n");

static const QString kPort = QStringLiteral(
    "Imported USB devices\n"
    "====================\n"
    "Port 01: device in use at High Speed(480Mbps)\n"
    "         QinHeng Electronics : CH340 serial converter (1a86:7523)\n"
    "           -> usbip://192.168.1.10:3240/1-2\n"
    "           -> remote bus/dev 001/002\n"
    "Port 02: device in use at Full Speed(12Mbps)\n"
    "         Logitech, Inc. : unknown product (046d:c52b)\n"
    "           -> usbip://pc-server:3240/1-4\n"
    "           -> remote bus/dev 001/004\n");

class TstUsbip : public QObject {
    Q_OBJECT
private slots:
    void parseList() {
        const auto got = UsbipClient::parseList(kList);
        QCOMPARE(got.size(), 2);
        QCOMPARE(got[0].busId, QStringLiteral("1-2"));
        QCOMPARE(got[0].description, QStringLiteral("QinHeng Electronics : CH340 serial converter (1a86:7523)"));
        QCOMPARE(got[0].vidPid, QStringLiteral("1a86:7523"));
        QCOMPARE(got[1].busId, QStringLiteral("1-4"));
        QCOMPARE(got[1].vidPid, QStringLiteral("046d:c52b"));
        QVERIFY(UsbipClient::parseList(QString()).isEmpty());
    }
    void parsePort() {
        const auto got = UsbipClient::parsePort(kPort);
        QCOMPARE(got.size(), 2);
        QCOMPARE(got[0].port, 1);
        QCOMPARE(got[0].speed, QStringLiteral("High Speed(480Mbps)"));
        QCOMPARE(got[0].description, QStringLiteral("QinHeng Electronics : CH340 serial converter (1a86:7523)"));
        QCOMPARE(got[0].vidPid, QStringLiteral("1a86:7523"));
        QCOMPARE(got[0].host, QStringLiteral("192.168.1.10"));
        QCOMPARE(got[0].service, QStringLiteral("3240"));
        QCOMPARE(got[0].busId, QStringLiteral("1-2"));
        QCOMPARE(got[1].port, 2);
        QCOMPARE(got[1].host, QStringLiteral("pc-server"));
        QCOMPARE(got[1].busId, QStringLiteral("1-4"));
        QVERIFY(UsbipClient::parsePort(QString()).isEmpty());
    }
    void parseTersePort() {
        const auto r = UsbipClient::parseTersePort(QStringLiteral("3\r\n"));
        QVERIFY(r.ok);
        QCOMPARE(r.value, 3);
        for (const char *bad : {"", "successfully attached to port 1", "0", "-1"}) QVERIFY(!UsbipClient::parseTersePort(QString::fromLatin1(bad)).ok);
    }
    void commandLines_data() {
        QTest::addColumn<int>("which");
        QTest::addColumn<int>("tcp");
        QTest::addColumn<QString>("want");
        QTest::newRow("list") << 0 << 0 << "list --remote 192.168.1.10";
        QTest::newRow("list default port") << 0 << 3240 << "list --remote 192.168.1.10";
        QTest::newRow("list custom port") << 0 << 4000 << "--tcp-port 4000 list --remote 192.168.1.10";
        QTest::newRow("attach") << 1 << 0 << "attach --remote 192.168.1.10 --bus-id 1-2 --terse";
        QTest::newRow("attach once custom port") << 2 << 4000 << "--tcp-port 4000 attach --remote 192.168.1.10 --bus-id 1-2 --terse --once";
        QTest::newRow("stop") << 3 << 0 << "attach --remote 192.168.1.10 --bus-id 1-2 --stop";
        QTest::newRow("stop all") << 4 << 0 << "attach --stop-all";
        QTest::newRow("detach") << 5 << 0 << "detach --port 3";
        QTest::newRow("detach all") << 6 << 0 << "detach --all";
        QTest::newRow("port") << 7 << 0 << "port";
        QTest::newRow("version") << 8 << 0 << "--version";
    }
    void commandLines() {
        QFETCH(int, which);
        QFETCH(int, tcp);
        QFETCH(QString, want);
        FakeRunner m;
        m.reply(want, which == 7 ? kPort : which == 0 ? kList : QStringLiteral("1\n"));
        UsbipClient c(m, QStringLiteral("usbip"));
        const QString h = QStringLiteral("192.168.1.10"), b = QStringLiteral("1-2");
        int callbacks = 0;
        const auto out = [&](const Outcome &r) { ++callbacks; QVERIFY2(r.ok, qPrintable(r.error)); };
        switch (which) {
        case 0: c.listRemote(h, tcp, [&](const Result<QList<Exportable>> &r) { ++callbacks; QVERIFY(r.ok); QCOMPARE(r.value.size(), 2); }); break;
        case 1: c.attach(h, tcp, b, false, [&](const Result<int> &r) { ++callbacks; QVERIFY(r.ok); QCOMPARE(r.value, 1); }); break;
        case 2: c.attach(h, tcp, b, true, [&](const Result<int> &r) { ++callbacks; QVERIFY(r.ok); }); break;
        case 3: c.stopAttach(h, tcp, b, out); break;
        case 4: c.stopAttachAll(out); break;
        case 5: c.detach(3, out); break;
        case 6: c.detachAll(out); break;
        case 7: c.port([&](const Result<QList<Imported>> &r) { ++callbacks; QVERIFY(r.ok); QCOMPARE(r.value.size(), 2); }); break;
        case 8: c.version([&](const Result<QString> &r) { ++callbacks; QVERIFY(r.ok); }); break;
        }
        QCOMPARE(callbacks, 1);
        QCOMPARE(m.keys(), QStringList{want});
    }
    void attachReturnsPort() {
        FakeRunner m;
        m.reply(QStringLiteral("attach --remote h --bus-id 1-2 --terse"), QStringLiteral("7\r\n"));
        int port = 0;
        UsbipClient(m, QStringLiteral("usbip")).attach(QStringLiteral("h"), 0, QStringLiteral("1-2"), false, [&](const Result<int> &r) { port = r.value; });
        QCOMPARE(port, 7);
    }
    void rejectsBadInput() {
        FakeRunner m;
        UsbipClient c(m, QStringLiteral("usbip"));
        int failures = 0;
        const auto f = [&](const Outcome &r) { failures += !r.ok; };
        c.listRemote(QStringLiteral("--remote"), 0, [&](const Result<QList<Exportable>> &r) { failures += !r.ok; });
        c.listRemote(QStringLiteral("h"), 80, [&](const Result<QList<Exportable>> &r) { failures += !r.ok; });
        c.attach(QStringLiteral("-h"), 0, QStringLiteral("1-2"), false, [&](const Result<int> &r) { failures += !r.ok; });
        c.attach(QStringLiteral("h"), 0, QStringLiteral("--all"), false, [&](const Result<int> &r) { failures += !r.ok; });
        c.stopAttach(QStringLiteral("h"), 0, QStringLiteral("x"), f);
        c.detach(0, f);
        c.detach(256, f);
        QCOMPARE(failures, 7);
        QVERIFY(m.calls.isEmpty());
    }
    void explainsMissingTool() {
        FakeRunner m;
        m.replyNotStarted(QStringLiteral("port"), QStringLiteral("No such file"));
        Result<QList<Imported>> got;
        UsbipClient(m, QStringLiteral("usbip")).port([&](const Result<QList<Imported>> &r) { got = r; });
        QVERIFY(!got.ok);
        QVERIFY(got.error.contains(QStringLiteral("installed")));
    }
};

QTEST_APPLESS_MAIN(TstUsbip)
#include "tst_usbip.moc"
