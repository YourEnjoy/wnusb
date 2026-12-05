#pragma once
#include "CommandRunner.h"
#include "Result.h"

#include <QList>
#include <QString>

namespace wnusb {

// Client-side wrapper for vadimgrn/usbip-win2 (pinned in cmake/pins.cmake).
// Command lines used (usbip-win2 v.0.9.7.7):
//   usbip [--tcp-port N] list   --remote H
//   usbip [--tcp-port N] attach --remote H --bus-id B --terse [--once]
//   usbip [--tcp-port N] attach --remote H --bus-id B --stop
//   usbip attach --stop-all
//   usbip port
//   usbip detach --port N | --all
//   usbip --version
// --tcp-port is a global option and must precede the subcommand; inside
// "attach", "-t" means --terse, so only long options are used.

struct Exportable {
    QString busId;
    QString description;
    QString vidPid;
};

struct Imported {
    int port = 0;
    QString speed;
    QString description;
    QString vidPid;
    QString host;
    QString service;
    QString busId;
};

class UsbipClient {
public:
    UsbipClient(ICommandRunner &runner, QString exe, int timeoutMs = 60000)
        : runner_(runner), exe_(std::move(exe)), timeoutMs_(timeoutMs) {}

    static QList<Exportable> parseList(const QString &out);
    static QList<Imported> parsePort(const QString &out);
    static Result<int> parseTersePort(const QString &out);

    void listRemote(const QString &host, int tcpPort, Callback<QList<Exportable>> cb);
    void attach(const QString &host, int tcpPort, const QString &busId, bool once, Callback<int> cb);
    void stopAttach(const QString &host, int tcpPort, const QString &busId, Callback<Unit> cb);
    void stopAttachAll(Callback<Unit> cb);
    void detach(int hubPort, Callback<Unit> cb);
    void detachAll(Callback<Unit> cb);
    void port(Callback<QList<Imported>> cb);
    void version(Callback<QString> cb);

    const QString &exe() const { return exe_; }

private:
    QStringList withGlobal(int tcpPort, const QStringList &args) const;
    ICommandRunner &runner_;
    QString exe_;
    int timeoutMs_;
};

} // namespace wnusb
