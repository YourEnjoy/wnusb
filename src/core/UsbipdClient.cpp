#include "UsbipdClient.h"

#include "Validate.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

namespace wnusb {

QString explainFailure(const QString &tool, const CommandResult &r) {
    QString text = QStringLiteral("%1: %2").arg(tool, r.failureText());
    const QString low = (r.stdErr + r.stdOut).toLower();
    if (!r.started) {
        text += QObject::tr("\nIs it installed? Set its location in the Tools menu.");
    } else if (r.exitCode == 3 || (low.contains(QLatin1String("access")) && low.contains(QLatin1String("denied")))) {
        text += QObject::tr("\nThis needs administrator rights; start the app as administrator.");
    }
    return text;
}

QString UsbDevice::state() const {
    if (attached()) return QObject::tr("Attached");
    if (shared() && forced) return QObject::tr("Shared (forced)");
    if (shared() && !connected()) return QObject::tr("Shared (unplugged)");
    if (shared()) return QObject::tr("Shared");
    if (busId == QLatin1String("IncompatibleHub")) return QObject::tr("Incompatible hub");
    return QObject::tr("Not shared");
}

Result<QList<UsbDevice>> UsbipdClient::parseState(const QString &json) {
    QJsonParseError pe;
    const auto doc = QJsonDocument::fromJson(json.toUtf8(), &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject() || !doc.object().value(QLatin1String("Devices")).isArray())
        return Result<QList<UsbDevice>>::failure(
            QObject::tr("Cannot parse `usbipd state` output (%1).").arg(pe.error != QJsonParseError::NoError ? pe.errorString() : QObject::tr("no Devices array")));

    static const QRegularExpression vp(QStringLiteral("VID_([0-9a-f]{4})&PID_([0-9a-f]{4})"), QRegularExpression::CaseInsensitiveOption);
    QList<UsbDevice> out;
    for (const auto &v : doc.object().value(QLatin1String("Devices")).toArray()) {
        const auto o = v.toObject();
        UsbDevice d;
        d.busId = o.value(QLatin1String("BusId")).toString();
        d.clientIp = o.value(QLatin1String("ClientIPAddress")).toString();
        d.description = o.value(QLatin1String("Description")).toString();
        d.instanceId = o.value(QLatin1String("InstanceId")).toString();
        d.forced = o.value(QLatin1String("IsForced")).toBool();
        d.persistedGuid = o.value(QLatin1String("PersistedGuid")).toString();
        if (const auto m = vp.match(d.instanceId); m.hasMatch())
            d.vidPid = (m.captured(1) + QLatin1Char(':') + m.captured(2)).toLower();
        out.append(d);
    }
    return Result<QList<UsbDevice>>::success(out);
}

void UsbipdClient::list(Callback<QList<UsbDevice>> cb) {
    runner_.run(exe_, {QStringLiteral("state")}, timeoutMs_, [cb](const CommandResult &r) {
        if (!r.ok()) return cb(Result<QList<UsbDevice>>::failure(explainFailure(QStringLiteral("usbipd state"), r)));
        cb(parseState(r.stdOut));
    });
}

void UsbipdClient::bind(const QString &busId, bool force, Callback<Unit> cb) {
    if (const auto e = validate::busId(busId); !e.isEmpty()) return cb(Outcome::failure(e));
    QStringList args{QStringLiteral("bind"), QStringLiteral("--busid"), busId};
    if (force) args << QStringLiteral("--force");
    runner_.run(exe_, args, timeoutMs_, [cb](const CommandResult &r) {
        cb(r.ok() ? Outcome::success({}) : Outcome::failure(explainFailure(QStringLiteral("usbipd bind"), r)));
    });
}

void UsbipdClient::unbind(const QString &busId, Callback<Unit> cb) {
    if (const auto e = validate::busId(busId); !e.isEmpty()) return cb(Outcome::failure(e));
    runner_.run(exe_, {QStringLiteral("unbind"), QStringLiteral("--busid"), busId}, timeoutMs_, [cb](const CommandResult &r) {
        cb(r.ok() ? Outcome::success({}) : Outcome::failure(explainFailure(QStringLiteral("usbipd unbind"), r)));
    });
}

void UsbipdClient::unbindAll(Callback<Unit> cb) {
    runner_.run(exe_, {QStringLiteral("unbind"), QStringLiteral("--all")}, timeoutMs_, [cb](const CommandResult &r) {
        cb(r.ok() ? Outcome::success({}) : Outcome::failure(explainFailure(QStringLiteral("usbipd unbind"), r)));
    });
}

void UsbipdClient::version(Callback<QString> cb) {
    runner_.run(exe_, {QStringLiteral("--help")}, timeoutMs_, [cb](const CommandResult &r) {
        if (!r.ok()) return cb(Result<QString>::failure(explainFailure(QStringLiteral("usbipd --help"), r)));
        cb(Result<QString>::success(r.stdOut.trimmed().section(QRegularExpression(QStringLiteral("[\r\n]")), 0, 0)));
    });
}

void UsbipdClient::serviceRunning(Callback<bool> cb) {
    runner_.run(QStringLiteral("sc.exe"), {QStringLiteral("query"), QStringLiteral("usbipd")}, timeoutMs_, [cb](const CommandResult &r) {
        if (!r.started) return cb(Result<bool>::failure(explainFailure(QStringLiteral("sc.exe"), r)));
        cb(Result<bool>::success(r.ok() && r.stdOut.contains(QLatin1String("RUNNING"))));
    });
}

} // namespace wnusb
