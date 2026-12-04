#include "CommandRunner.h"
#include "ToolLocator.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QtTest>

using namespace wnusb;

class TstRunner : public QObject {
    Q_OBJECT
    CommandResult runSync(ICommandRunner &r, const QString &prog, const QStringList &args, int timeoutMs, int *calls = nullptr) {
        CommandResult out;
        QEventLoop loop;
        int n = 0;
        r.run(prog, args, timeoutMs, [&](const CommandResult &res) {
            ++n;
            out = res;
            QMetaObject::invokeMethod(&loop, &QEventLoop::quit, Qt::QueuedConnection);
        });
        QTimer::singleShot(10000, &loop, &QEventLoop::quit);
        loop.exec();
        QTest::qWait(50); // a second callback would show up here
        if (calls) *calls = n;
        return out;
    }
private slots:
#ifndef Q_OS_WIN
    void capturesOutputAndExitCode() {
        ProcessRunner r;
        int n = 0;
        const auto res = runSync(r, QStringLiteral("/bin/sh"), {QStringLiteral("-c"), QStringLiteral("echo out; echo err 1>&2; exit 3")}, 5000, &n);
        QCOMPARE(n, 1);
        QVERIFY(res.started);
        QCOMPARE(res.exitCode, 3);
        QVERIFY(!res.ok());
        QCOMPARE(res.stdOut.trimmed(), QStringLiteral("out"));
        QCOMPARE(res.stdErr.trimmed(), QStringLiteral("err"));
        QVERIFY(res.failureText().contains(QStringLiteral("3")));
    }
    void successIsOk() {
        ProcessRunner r;
        const auto res = runSync(r, QStringLiteral("/bin/sh"), {QStringLiteral("-c"), QStringLiteral("true")}, 5000);
        QVERIFY(res.ok());
    }
    void argumentsAreNotInterpretedByAShell() {
        ProcessRunner r;
        const auto res = runSync(r, QStringLiteral("/bin/echo"), {QStringLiteral("a;b"), QStringLiteral("$HOME")}, 5000);
        QCOMPARE(res.stdOut.trimmed(), QStringLiteral("a;b $HOME"));
    }
    void timeoutKillsProcess() {
        ProcessRunner r;
        QElapsedTimer t;
        t.start();
        int n = 0;
        const auto res = runSync(r, QStringLiteral("/bin/sleep"), {QStringLiteral("30")}, 300, &n);
        QCOMPARE(n, 1);
        QVERIFY(res.timedOut);
        QVERIFY(!res.ok());
        QVERIFY(t.elapsed() < 8000);
    }
#endif
    void missingProgramReportsNotStarted() {
        ProcessRunner r;
        int n = 0;
        const auto res = runSync(r, QStringLiteral("/definitely/not/here/usbipd"), {}, 5000, &n);
        QCOMPARE(n, 1);
        QVERIFY(!res.started);
        QVERIFY(!res.ok());
        QVERIFY(!res.failureText().isEmpty());
    }
    void loggingRunnerLogsCommandAndResult() {
        struct Fake : ICommandRunner {
            void run(const QString &, const QStringList &, int, ResultCallback done) override {
                CommandResult r;
                r.started = true;
                r.exitCode = 1;
                r.stdErr = QStringLiteral("boom");
                done(r);
            }
        } fake;
        QStringList lines;
        LoggingRunner lr(fake, [&](const QString &l) { lines << l; });
        int n = 0;
        lr.run(QStringLiteral("usbipd"), {QStringLiteral("bind"), QStringLiteral("--busid"), QStringLiteral("1-2")}, 1000, [&](const CommandResult &) { ++n; });
        QCOMPARE(n, 1);
        QVERIFY(lines.first().contains(QStringLiteral("usbipd bind --busid 1-2")));
        QVERIFY(lines.join('\n').contains(QStringLiteral("boom")));
    }
    void toolLocatorOrder() {
        ToolLocator l;
        l.fileExists = [](const QString &p) { return p == QStringLiteral("C:/default/usbipd.exe"); };
        l.pathLookup = [](const QString &n) { return n == QStringLiteral("usbipd.exe") ? QStringLiteral("D:/path/usbipd.exe") : QString(); };
        const QString def = QStringLiteral("C:/default/usbipd.exe"), name = QStringLiteral("usbipd.exe");
        QCOMPARE(l.locate(QStringLiteral("X:/cfg.exe"), QStringLiteral("E:/env.exe"), def, name), QStringLiteral("X:/cfg.exe"));
        QCOMPARE(l.locate({}, QStringLiteral("E:/env.exe"), def, name), QStringLiteral("E:/env.exe"));
        QCOMPARE(l.locate({}, {}, def, name), def);
        QCOMPARE(l.locate({}, {}, QStringLiteral("C:/missing.exe"), name), QStringLiteral("D:/path/usbipd.exe"));
        l.pathLookup = [](const QString &) { return QString(); };
        QCOMPARE(l.locate({}, {}, QStringLiteral("C:/missing.exe"), name), name);
    }
    void versionCompare() {
        QCOMPARE(compareVersion(QStringLiteral("usbipd-win 5.3.0"), QStringLiteral("5.3.0")), VersionMatch::Match);
        QCOMPARE(compareVersion(QStringLiteral("usbipd-win 5.2.0"), QStringLiteral("5.3.0")), VersionMatch::Differs);
    }
};

QTEST_GUILESS_MAIN(TstRunner)
#include "tst_runner.moc"
