#pragma once
#include "CommandRunner.h"
#include "Result.h"

#include <QList>
#include <QString>

namespace wnusb {

// Server-side wrapper for dorssel/usbipd-win (pinned in cmake/pins.cmake).
// Command lines used (usbipd-win v5.3.0):
//   usbipd state                        JSON list of all USB devices
//   usbipd bind --busid B [--force]     start sharing a device
//   usbipd unbind --busid B | --all     stop sharing
//   usbipd --help                       first line is "<product> <version>"
// `usbipd attach` is not used: upstream only supports WSL there.

struct UsbDevice {
    QString busId;       // empty when the device is unplugged
    QString vidPid;      // lower-case "1a86:7523", may be empty
    QString description;
    QString instanceId;
    QString persistedGuid; // non-empty when bound (shared)
    QString clientIp;      // non-empty when attached
    bool forced = false;

    bool connected() const { return !busId.isEmpty(); }
    bool shared() const { return !persistedGuid.isEmpty(); }
    bool attached() const { return !clientIp.isEmpty(); }
    bool bindable() const { return connected() && busId != QLatin1String("IncompatibleHub"); }
    QString state() const;
};

class UsbipdClient {
public:
    UsbipdClient(ICommandRunner &runner, QString exe, int timeoutMs = 60000)
        : runner_(runner), exe_(std::move(exe)), timeoutMs_(timeoutMs) {}

    static Result<QList<UsbDevice>> parseState(const QString &json);

    void list(Callback<QList<UsbDevice>> cb);
    void bind(const QString &busId, bool force, Callback<Unit> cb);
    void unbind(const QString &busId, Callback<Unit> cb);
    void unbindAll(Callback<Unit> cb);
    void version(Callback<QString> cb);
    void serviceRunning(Callback<bool> cb);

    const QString &exe() const { return exe_; }

private:
    ICommandRunner &runner_;
    QString exe_;
    int timeoutMs_;
};

// Adds actionable hints (elevation, missing install) to a failed command.
QString explainFailure(const QString &tool, const CommandResult &r);

} // namespace wnusb
