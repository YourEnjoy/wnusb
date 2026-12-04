#include "UsbipClient.h"

#include "Pins.h"
#include "UsbipdClient.h" // explainFailure
#include "Validate.h"

#include <QRegularExpression>

namespace wnusb {

namespace {
const QRegularExpression &tailIdRe() {
    static const QRegularExpression re(QStringLiteral(R"(\(([0-9a-fA-F]{4}):([0-9a-fA-F]{4})\)\s*$)"));
    return re;
}
QString vidPidOf(const QString &text) {
    const auto m = tailIdRe().match(text);
    return m.hasMatch() ? (m.captured(1) + QLatin1Char(':') + m.captured(2)).toLower() : QString();
}
QStringList splitLines(const QString &s) { return s.split(QLatin1Char('\n')); }
QString trimR(QString s) {
    while (s.endsWith(QLatin1Char('\r'))) s.chop(1);
    return s;
}
} // namespace

QList<Exportable> UsbipClient::parseList(const QString &out) {
    static const QRegularExpression busRe(QStringLiteral(R"(^\s*([0-9]+-[0-9]+(?:\.[0-9]+)*)\s*:\s*(.*\S)\s*$)"));
    QList<Exportable> devs;
    for (const auto &raw : splitLines(out)) {
        const auto m = busRe.match(trimR(raw));
        if (!m.hasMatch()) continue;
        devs.append({m.captured(1), m.captured(2), vidPidOf(m.captured(2))});
    }
    return devs;
}

QList<Imported> UsbipClient::parsePort(const QString &out) {
    static const QRegularExpression headRe(QStringLiteral(R"(^Port\s+(\d+):\s+device in use at\s+(.*\S)\s*$)"));
    static const QRegularExpression urlRe(QStringLiteral(R"(^\s*->\s+usbip://(.+):([^:/]+)/(\S+)\s*$)"));
    QList<Imported> devs;
    for (const auto &raw : splitLines(out)) {
        const QString line = trimR(raw);
        if (const auto m = headRe.match(line); m.hasMatch()) {
            Imported d;
            d.port = m.captured(1).toInt();
            d.speed = m.captured(2);
            devs.append(d);
            continue;
        }
        if (devs.isEmpty()) continue;
        Imported &cur = devs.last();
        if (const auto m = urlRe.match(line); m.hasMatch()) {
            cur.host = m.captured(1);
            cur.service = m.captured(2);
            cur.busId = m.captured(3);
            continue;
        }
        const QString t = line.trimmed();
        if (cur.description.isEmpty() && !t.isEmpty() && !t.startsWith(QLatin1String("->"))) {
            cur.description = t;
            cur.vidPid = vidPidOf(t);
        }
    }
    return devs;
}

Result<int> UsbipClient::parseTersePort(const QString &out) {
    bool ok = false;
    const int n = out.trimmed().toInt(&ok);
    if (!ok || n < 1)
        return Result<int>::failure(QObject::tr("Unexpected `usbip attach --terse` output: \"%1\"").arg(out.trimmed()));
    return Result<int>::success(n);
}

QStringList UsbipClient::withGlobal(int tcpPort, const QStringList &args) const {
    if (tcpPort == 0 || tcpPort == pins::kDefaultUsbipPort) return args;
    return QStringList{QStringLiteral("--tcp-port"), QString::number(tcpPort)} + args;
}

namespace {
QString checkRemote(const QString &host, int tcpPort) {
    if (auto e = validate::host(host); !e.isEmpty()) return e;
    if (tcpPort != 0 && tcpPort != pins::kDefaultUsbipPort) return validate::tcpPort(tcpPort);
    return {};
}
} // namespace

void UsbipClient::listRemote(const QString &host, int tcpPort, Callback<QList<Exportable>> cb) {
    if (auto e = checkRemote(host, tcpPort); !e.isEmpty()) return cb(Result<QList<Exportable>>::failure(e));
    runner_.run(exe_, withGlobal(tcpPort, {QStringLiteral("list"), QStringLiteral("--remote"), host}), timeoutMs_,
                [cb](const CommandResult &r) {
                    if (!r.ok()) return cb(Result<QList<Exportable>>::failure(explainFailure(QStringLiteral("usbip list"), r)));
                    cb(Result<QList<Exportable>>::success(parseList(r.stdOut)));
                });
}

void UsbipClient::attach(const QString &host, int tcpPort, const QString &busId, bool once, Callback<int> cb) {
    if (auto e = checkRemote(host, tcpPort); !e.isEmpty()) return cb(Result<int>::failure(e));
    if (auto e = validate::busId(busId); !e.isEmpty()) return cb(Result<int>::failure(e));
    QStringList args{QStringLiteral("attach"), QStringLiteral("--remote"), host, QStringLiteral("--bus-id"), busId, QStringLiteral("--terse")};
    if (once) args << QStringLiteral("--once");
    runner_.run(exe_, withGlobal(tcpPort, args), timeoutMs_, [cb](const CommandResult &r) {
        if (!r.ok()) return cb(Result<int>::failure(explainFailure(QStringLiteral("usbip attach"), r)));
        cb(parseTersePort(r.stdOut));
    });
}

void UsbipClient::stopAttach(const QString &host, int tcpPort, const QString &busId, Callback<Unit> cb) {
    if (auto e = checkRemote(host, tcpPort); !e.isEmpty()) return cb(Outcome::failure(e));
    if (auto e = validate::busId(busId); !e.isEmpty()) return cb(Outcome::failure(e));
    runner_.run(exe_, withGlobal(tcpPort, {QStringLiteral("attach"), QStringLiteral("--remote"), host, QStringLiteral("--bus-id"), busId, QStringLiteral("--stop")}),
                timeoutMs_, [cb](const CommandResult &r) {
                    cb(r.ok() ? Outcome::success({}) : Outcome::failure(explainFailure(QStringLiteral("usbip attach --stop"), r)));
                });
}

void UsbipClient::stopAttachAll(Callback<Unit> cb) {
    runner_.run(exe_, {QStringLiteral("attach"), QStringLiteral("--stop-all")}, timeoutMs_, [cb](const CommandResult &r) {
        cb(r.ok() ? Outcome::success({}) : Outcome::failure(explainFailure(QStringLiteral("usbip attach --stop-all"), r)));
    });
}

void UsbipClient::detach(int hubPort, Callback<Unit> cb) {
    if (auto e = validate::hubPort(hubPort); !e.isEmpty()) return cb(Outcome::failure(e));
    runner_.run(exe_, {QStringLiteral("detach"), QStringLiteral("--port"), QString::number(hubPort)}, timeoutMs_, [cb](const CommandResult &r) {
        cb(r.ok() ? Outcome::success({}) : Outcome::failure(explainFailure(QStringLiteral("usbip detach"), r)));
    });
}

void UsbipClient::detachAll(Callback<Unit> cb) {
    runner_.run(exe_, {QStringLiteral("detach"), QStringLiteral("--all")}, timeoutMs_, [cb](const CommandResult &r) {
        cb(r.ok() ? Outcome::success({}) : Outcome::failure(explainFailure(QStringLiteral("usbip detach"), r)));
    });
}

void UsbipClient::port(Callback<QList<Imported>> cb) {
    runner_.run(exe_, {QStringLiteral("port")}, timeoutMs_, [cb](const CommandResult &r) {
        if (!r.ok()) return cb(Result<QList<Imported>>::failure(explainFailure(QStringLiteral("usbip port"), r)));
        cb(Result<QList<Imported>>::success(parsePort(r.stdOut)));
    });
}

void UsbipClient::version(Callback<QString> cb) {
    runner_.run(exe_, {QStringLiteral("--version")}, timeoutMs_, [cb](const CommandResult &r) {
        if (!r.ok()) return cb(Result<QString>::failure(explainFailure(QStringLiteral("usbip --version"), r)));
        cb(Result<QString>::success(r.stdOut.trimmed().section(QRegularExpression(QStringLiteral("[\r\n]")), 0, 0)));
    });
}

} // namespace wnusb
