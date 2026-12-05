#pragma once
#include <QString>

// Checks user input before it becomes argv for an upstream CLI, so a value can
// never be mistaken for an option. Each function returns an empty string when
// the value is valid, otherwise an error message.
namespace wnusb::validate {
QString busId(const QString &s);
QString vidPid(const QString &s);
QString host(const QString &s);
QString tcpPort(int port);
QString hubPort(int port);
} // namespace wnusb::validate
