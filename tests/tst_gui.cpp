#include "ClientWindow.h"
#include "FakeRunner.h"
#include "I18n.h"
#include "ServerWindow.h"

#include <QLabel>
#include <QMenuBar>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QTableWidget>
#include <QtTest>

using namespace wnusb;
using wnusb::test::FakeRunner;

static const char *kState = R"JSON({"Devices":[
 {"BusId":"1-2","ClientIPAddress":null,"Description":"USB-SERIAL CH340 (COM3)","InstanceId":"USB\\VID_1A86&PID_7523\\a","IsForced":false,"PersistedGuid":null,"StubInstanceId":null},
 {"BusId":"1-4","ClientIPAddress":"192.168.1.20","Description":"USB Input Device","InstanceId":"USB\\VID_046D&PID_C52B\\b","IsForced":false,"PersistedGuid":"11111111-2222-3333-4444-555555555555","StubInstanceId":"x"}
]})JSON";

static ui::ToolConfig cfg(const QString &name) {
    ui::ToolConfig c;
    c.settingsKey = QStringLiteral("tools/") + name;
    c.envVar = QStringLiteral("WNUSB_TEST_UNSET_") + name.toUpper();
    c.defaultPath = QStringLiteral("/nonexistent/") + name;
    c.exeName = name;
    c.locator.fileExists = [](const QString &) { return false; };
    c.locator.pathLookup = [](const QString &) { return QString(); };
    return c;
}

class TstGui : public QObject {
    Q_OBJECT
private:
    static void selectRow(QTableWidget *t, int row) { t->selectRow(row); }
    static QPushButton *button(QWidget *w, const QString &name) { return w->findChild<QPushButton *>(name); }

private slots:
    void serverListsAndShares() {
        FakeRunner m;
        m.reply(QStringLiteral("state"), QString::fromLatin1(kState));
        m.reply(QStringLiteral("--help"), QStringLiteral("usbipd-win 5.3.0\n"));
        m.reply(QStringLiteral("query usbipd"), QStringLiteral("STATE : 4 RUNNING"));
        ServerWindow w(m, cfg(QStringLiteral("usbipd")));
        QStringList errors;
        QStringList confirms;
        w.errorSink = [&](const QString &, const QString &msg) { errors << msg; };
        w.confirmSink = [&](const QString &, const QString &msg) { confirms << msg; return true; };
        w.refresh();
        QCOMPARE(w.table()->rowCount(), 2);
        QCOMPARE(w.table()->item(0, 1)->text(), QStringLiteral("1a86:7523"));
        QCOMPARE(w.table()->item(0, 2)->text(), QStringLiteral("Not shared"));
        QCOMPARE(w.table()->item(1, 2)->text(), QStringLiteral("Attached"));
        QVERIFY(w.toolStatusText().contains(QStringLiteral("OK")));
        QVERIFY(w.toolStatusText().contains(QStringLiteral("running")));

        QVERIFY(!button(&w, QStringLiteral("shareButton"))->isEnabled());
        selectRow(w.table(), 0);
        QVERIFY(button(&w, QStringLiteral("shareButton"))->isEnabled());
        QVERIFY(!button(&w, QStringLiteral("unshareButton"))->isEnabled());
        m.calls.clear();
        button(&w, QStringLiteral("shareButton"))->click();
        QVERIFY(m.keys().contains(QStringLiteral("bind --busid 1-2")));
        QCOMPARE(confirms.size(), 1);
        QVERIFY(confirms[0].contains(QStringLiteral("unencrypted")));
        QVERIFY(errors.isEmpty());
        QVERIFY(w.statusText().contains(QStringLiteral("Shared 1-2")));
        QVERIFY(w.logView()->toPlainText().contains(QStringLiteral("bind --busid 1-2")));
    }
    void serverShareDeclinedRunsNothing() {
        FakeRunner m;
        m.reply(QStringLiteral("state"), QString::fromLatin1(kState));
        ServerWindow w(m, cfg(QStringLiteral("usbipd")));
        w.confirmSink = [](const QString &, const QString &) { return false; };
        w.refreshDevices();
        selectRow(w.table(), 0);
        m.calls.clear();
        w.shareSelected(false);
        QVERIFY(m.calls.isEmpty());
    }
    void serverForceShare() {
        FakeRunner m;
        m.reply(QStringLiteral("state"), QString::fromLatin1(kState));
        ServerWindow w(m, cfg(QStringLiteral("usbipd")));
        w.confirmSink = [](const QString &, const QString &) { return true; };
        w.refreshDevices();
        selectRow(w.table(), 0);
        w.shareSelected(true);
        QVERIFY(m.keys().contains(QStringLiteral("bind --busid 1-2 --force")));
    }
    void serverShowsErrorWhenToolMissing() {
        FakeRunner m;
        m.replyNotStarted(QStringLiteral("state"), QStringLiteral("not found"));
        ServerWindow w(m, cfg(QStringLiteral("usbipd")));
        QStringList errors;
        w.errorSink = [&](const QString &, const QString &msg) { errors << msg; };
        w.refreshDevices();
        QCOMPARE(errors.size(), 1);
        QVERIFY(errors[0].contains(QStringLiteral("installed")));
        QVERIFY(w.statusText().contains(QStringLiteral("Cannot list devices")));
    }
    void serverShareFailureIsShown() {
        FakeRunner m;
        m.reply(QStringLiteral("state"), QString::fromLatin1(kState));
        m.reply(QStringLiteral("bind --busid 1-2"), QString(), 3, QStringLiteral("Access denied"));
        ServerWindow w(m, cfg(QStringLiteral("usbipd")));
        QStringList errors;
        w.errorSink = [&](const QString &, const QString &msg) { errors << msg; };
        w.confirmSink = [](const QString &, const QString &) { return true; };
        w.refreshDevices();
        selectRow(w.table(), 0);
        w.shareSelected(false);
        QCOMPARE(errors.size(), 1);
        QVERIFY(errors[0].contains(QStringLiteral("administrator")));
    }

    void clientListsAttachesDetaches() {
        FakeRunner m;
        m.reply(QStringLiteral("--version"), QStringLiteral("usbip-win2 0.9.7.7\n"));
        m.reply(QStringLiteral("list --remote 192.168.1.10"),
                QStringLiteral("    1-2     : QinHeng Electronics : CH340 serial converter (1a86:7523)\r\n            : USB\\VID_1A86\r\n"));
        m.reply(QStringLiteral("attach --remote 192.168.1.10 --bus-id 1-2 --terse"), QStringLiteral("1\n"));
        m.reply(QStringLiteral("port"),
                QStringLiteral("Imported USB devices\n====================\nPort 01: device in use at High Speed(480Mbps)\n"
                               "         QinHeng Electronics : CH340 serial converter (1a86:7523)\n           -> usbip://192.168.1.10:3240/1-2\n"));
        ClientWindow w(m, cfg(QStringLiteral("usbip")));
        QStringList errors;
        w.errorSink = [&](const QString &, const QString &msg) { errors << msg; };
        w.confirmSink = [](const QString &, const QString &) { return true; };
        w.setConnection(QStringLiteral("192.168.1.10"), 3240);
        QCOMPARE(w.host(), QStringLiteral("192.168.1.10"));

        w.checkTool();
        QVERIFY(w.toolStatusText().contains(QStringLiteral("OK")));
        w.listRemote();
        QCOMPARE(w.remoteTable()->rowCount(), 1);
        QCOMPARE(w.remoteTable()->item(0, 1)->text(), QStringLiteral("1a86:7523"));

        QVERIFY(!button(&w, QStringLiteral("attachButton"))->isEnabled());
        selectRow(w.remoteTable(), 0);
        button(&w, QStringLiteral("attachButton"))->click();
        QVERIFY(m.keys().contains(QStringLiteral("attach --remote 192.168.1.10 --bus-id 1-2 --terse")));
        QVERIFY(w.statusText().contains(QStringLiteral("virtual port 1")));
        QCOMPARE(w.attachedTable()->rowCount(), 1);
        QCOMPARE(w.attachedTable()->item(0, 1)->text(), QStringLiteral("1a86:7523"));

        selectRow(w.attachedTable(), 0);
        QVERIFY(button(&w, QStringLiteral("detachButton"))->isEnabled());
        button(&w, QStringLiteral("detachButton"))->click();
        QVERIFY(m.keys().contains(QStringLiteral("detach --port 1")));
        QVERIFY(errors.isEmpty());
    }
    void clientRejectsBadHostWithoutRunningAnything() {
        FakeRunner m;
        ClientWindow w(m, cfg(QStringLiteral("usbip")));
        QStringList errors;
        w.errorSink = [&](const QString &, const QString &msg) { errors << msg; };
        w.setConnection(QStringLiteral("--remote"), 3240);
        w.listRemote();
        QCOMPARE(errors.size(), 1);
        QVERIFY(m.calls.isEmpty());
    }
    void clientCustomPort() {
        FakeRunner m;
        ClientWindow w(m, cfg(QStringLiteral("usbip")));
        w.setConnection(QStringLiteral("pc-server"), 4000);
        w.listRemote();
        QCOMPARE(m.keys(), QStringList{QStringLiteral("--tcp-port 4000 list --remote pc-server")});
    }
    void clientDetachAllDeclined() {
        FakeRunner m;
        ClientWindow w(m, cfg(QStringLiteral("usbip")));
        w.confirmSink = [](const QString &, const QString &) { return false; };
        w.detachAll();
        QVERIFY(m.calls.isEmpty());
    }
    void bannersMentionPlaintext() {
        FakeRunner m;
        ServerWindow s(m, cfg(QStringLiteral("usbipd")));
        ClientWindow c(m, cfg(QStringLiteral("usbip")));
        for (QWidget *w : {static_cast<QWidget *>(&s), static_cast<QWidget *>(&c)}) {
            auto *l = w->findChild<QLabel *>(QStringLiteral("securityBanner"));
            QVERIFY(l);
            QVERIFY(l->text().contains(QStringLiteral("plain text")));
        }
    }
    void languageMenuSwitchesToChineseAndPersists() {
        QSettings settings(QStringLiteral("wnusb-test"), QStringLiteral("tst_gui_i18n"));
        settings.clear();
        i18n::LanguageController languages;
        languages.install(&settings);
        QCOMPARE(languages.preference(), i18n::Language::System);
        QCOMPARE(i18n::toSettingsValue(languages.preference()), QStringLiteral("system"));

        FakeRunner m;
        auto tool = cfg(QStringLiteral("usbipd"));
        tool.settings = &settings;
        ServerWindow w(m, tool, &languages);
        QVERIFY(w.menuBar()->actions().size() >= 2);
        QVERIFY(w.findChild<QLabel *>(QStringLiteral("securityBanner"))->text().contains(QStringLiteral("plain text")));

        languages.setPreference(i18n::Language::ChineseSimplified, &settings);
        QCOMPARE(settings.value(i18n::settingsKey()).toString(), QStringLiteral("zh_CN"));
        QCOMPARE(languages.active(), i18n::Language::ChineseSimplified);
        const QString banner = w.findChild<QLabel *>(QStringLiteral("securityBanner"))->text();
        QVERIFY(banner.contains(QStringLiteral("明文")) || banner.contains(QStringLiteral("安全")));
        QVERIFY(w.windowTitle().contains(QStringLiteral("服务器")) || w.windowTitle().contains(QStringLiteral("wnusb")));
        QVERIFY(w.findChild<QPushButton *>(QStringLiteral("shareButton"))->text().contains(QStringLiteral("共享")));

        languages.setPreference(i18n::Language::English, &settings);
        QCOMPARE(settings.value(i18n::settingsKey()).toString(), QStringLiteral("en"));
        QVERIFY(w.findChild<QLabel *>(QStringLiteral("securityBanner"))->text().contains(QStringLiteral("plain text")));
        QCOMPARE(w.findChild<QPushButton *>(QStringLiteral("shareButton"))->text(), QStringLiteral("Share"));
        settings.clear();
    }
};

QTEST_MAIN(TstGui)
#include "tst_gui.moc"
