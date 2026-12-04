#pragma once
#include "CommandRunner.h"

#include <QHash>
#include <QList>

namespace wnusb::test {

// Stands in for the upstream CLIs. Replies are keyed by the space-joined
// arguments; unknown commands succeed with empty output. The callback runs
// synchronously, which the ICommandRunner contract allows.
class FakeRunner : public ICommandRunner {
public:
    struct Call {
        QString program;
        QStringList args;
        QString key() const { return args.join(QLatin1Char(' ')); }
    };

    QList<Call> calls;
    QHash<QString, CommandResult> replies;

    void reply(const QString &key, const QString &out, int exitCode = 0, const QString &err = QString()) {
        CommandResult r;
        r.started = true;
        r.exitCode = exitCode;
        r.stdOut = out;
        r.stdErr = err;
        replies.insert(key, r);
    }
    void replyNotStarted(const QString &key, const QString &why) {
        CommandResult r;
        r.started = false;
        r.startError = why;
        replies.insert(key, r);
    }
    QStringList keys() const {
        QStringList k;
        for (const auto &c : calls) k << c.key();
        return k;
    }

    void run(const QString &program, const QStringList &args, int, ResultCallback done) override {
        calls.append({program, args});
        CommandResult r;
        r.started = true;
        r.exitCode = 0;
        const auto it = replies.constFind(args.join(QLatin1Char(' ')));
        if (it != replies.constEnd()) r = *it;
        done(r);
    }
};

} // namespace wnusb::test
