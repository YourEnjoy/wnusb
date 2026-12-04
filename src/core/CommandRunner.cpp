#include "CommandRunner.h"

#include <QPointer>
#include <QProcess>
#include <QTimer>
#include <memory>

namespace wnusb {

QString CommandResult::failureText() const {
    if (ok()) return {};
    if (!started) return QObject::tr("cannot start program: %1").arg(startError);
    if (timedOut) return QObject::tr("timed out");
    QString msg = stdErr.trimmed();
    if (msg.isEmpty()) msg = stdOut.trimmed();
    return QObject::tr("exit code %1: %2").arg(exitCode).arg(msg);
}

QString commandLine(const QString &program, const QStringList &args) {
    QStringList parts;
    for (QString p : QStringList{program} + args) {
        if (p.isEmpty() || p.contains(QLatin1Char(' ')) || p.contains(QLatin1Char('\t')) || p.contains(QLatin1Char('"')))
            p = QLatin1Char('"') + p.replace(QLatin1Char('"'), QLatin1String("\\\"")) + QLatin1Char('"');
        parts << p;
    }
    return parts.join(QLatin1Char(' '));
}

void ProcessRunner::run(const QString &program, const QStringList &args, int timeoutMs, ResultCallback done) {
    auto *proc = new QProcess(this);
    auto finished = std::make_shared<bool>(false);
    auto *timer = new QTimer(proc);
    timer->setSingleShot(true);

    auto finish = [proc, finished, done = std::move(done)](CommandResult res) {
        if (*finished) return;
        *finished = true;
        res.stdOut = QString::fromUtf8(proc->readAllStandardOutput());
        res.stdErr = QString::fromUtf8(proc->readAllStandardError());
        proc->deleteLater();
        done(res);
    };

    connect(proc, &QProcess::errorOccurred, proc, [proc, finish](QProcess::ProcessError err) {
        if (err == QProcess::FailedToStart) {
            CommandResult r;
            r.startError = proc->errorString();
            finish(r);
        }
    });
    connect(proc, &QProcess::finished, proc, [finish](int code, QProcess::ExitStatus st) {
        CommandResult r;
        r.started = true;
        r.exitCode = st == QProcess::NormalExit ? code : -1;
        finish(r);
    });
    connect(timer, &QTimer::timeout, proc, [proc, finish]() {
        CommandResult r;
        r.started = true;
        r.timedOut = true;
        proc->kill();
        finish(r);
    });

#ifdef Q_OS_WIN
    proc->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a) { a->flags |= 0x08000000; /* CREATE_NO_WINDOW */ });
#endif
    proc->setProgram(program);
    proc->setArguments(args);
    timer->start(timeoutMs);
    proc->start();
}

void LoggingRunner::run(const QString &program, const QStringList &args, int timeoutMs, ResultCallback done) {
    sink_(QStringLiteral("> ") + commandLine(program, args));
    inner_.run(program, args, timeoutMs, [sink = sink_, done = std::move(done)](const CommandResult &r) {
        if (r.ok()) {
            sink(QObject::tr("  ok"));
        } else {
            sink(QStringLiteral("  ") + QObject::tr("FAILED: %1").arg(r.failureText()));
        }
        done(r);
    });
}

} // namespace wnusb
