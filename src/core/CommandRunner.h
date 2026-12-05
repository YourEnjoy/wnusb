#pragma once
#include <QObject>
#include <QString>
#include <QStringList>
#include <functional>

namespace wnusb {

struct CommandResult {
    bool started = false;
    bool timedOut = false;
    int exitCode = -1;
    QString stdOut;
    QString stdErr;
    QString startError;

    bool ok() const { return started && !timedOut && exitCode == 0; }
    // One-line human description of a failure (empty when ok()).
    QString failureText() const;
};

using ResultCallback = std::function<void(const CommandResult &)>;

// Runs an external program without a shell. Implementations must invoke the
// callback exactly once. ProcessRunner calls it from the event loop; test
// doubles may call it synchronously.
class ICommandRunner {
public:
    virtual ~ICommandRunner() = default;
    virtual void run(const QString &program, const QStringList &args, int timeoutMs, ResultCallback done) = 0;
};

QString commandLine(const QString &program, const QStringList &args);

class ProcessRunner : public QObject, public ICommandRunner {
    Q_OBJECT
public:
    explicit ProcessRunner(QObject *parent = nullptr) : QObject(parent) {}
    void run(const QString &program, const QStringList &args, int timeoutMs, ResultCallback done) override;
};

// Reports every command and its outcome to a sink (the UI log pane).
class LoggingRunner : public ICommandRunner {
public:
    LoggingRunner(ICommandRunner &inner, std::function<void(const QString &)> sink)
        : inner_(inner), sink_(std::move(sink)) {}
    void run(const QString &program, const QStringList &args, int timeoutMs, ResultCallback done) override;

private:
    ICommandRunner &inner_;
    std::function<void(const QString &)> sink_;
};

} // namespace wnusb
