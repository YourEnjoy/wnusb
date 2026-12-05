#include "Validate.h"

#include <QHostAddress>
#include <QObject>
#include <QRegularExpression>

namespace wnusb::validate {

QString busId(const QString &s) {
    static const QRegularExpression re(QStringLiteral(R"(^[0-9]{1,5}-[0-9]{1,5}(\.[0-9]{1,5})*$)"));
    return re.match(s).hasMatch() ? QString() : QObject::tr("Invalid bus id \"%1\" (expected e.g. 1-2).").arg(s);
}

QString vidPid(const QString &s) {
    static const QRegularExpression re(QStringLiteral("^[0-9a-fA-F]{4}:[0-9a-fA-F]{4}$"));
    return re.match(s).hasMatch() ? QString() : QObject::tr("Invalid hardware id \"%1\" (expected VID:PID in hex).").arg(s);
}

QString host(const QString &s) {
    static const QRegularExpression re(QStringLiteral("^[A-Za-z0-9]([A-Za-z0-9.-]{0,251}[A-Za-z0-9])?$"));
    QHostAddress addr;
    if (addr.setAddress(s) || re.match(s).hasMatch()) return {};
    return QObject::tr("Invalid host \"%1\".").arg(s);
}

QString tcpPort(int port) {
    return (port >= 1024 && port <= 65535) ? QString() : QObject::tr("Invalid TCP port %1 (usbip requires 1024-65535).").arg(port);
}

QString hubPort(int port) {
    return (port >= 1 && port <= 255) ? QString() : QObject::tr("Invalid virtual hub port %1 (expected 1-255).").arg(port);
}

} // namespace wnusb::validate
