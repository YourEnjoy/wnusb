#pragma once
#include "ToolLocator.h"

#include <QDialog>
#include <QSettings>
#include <QString>

class QLabel;
class QPlainTextEdit;
class QWidget;

namespace wnusb::ui {

// Where one upstream executable is found; the user can override it in the UI.
struct ToolConfig {
    QString settingsKey; // e.g. "tools/usbipd"
    QString envVar;      // e.g. "WNUSB_USBIPD_EXE"
    QString defaultPath;
    QString exeName;
    ToolLocator locator = ToolLocator::system();
    QSettings *settings = nullptr; // not owned; may be null

    QString configured() const;
    QString resolve() const;
};

QLabel *makeSecurityBanner(QWidget *parent);
QPlainTextEdit *makeLogView(QWidget *parent);
void appendLog(QPlainTextEdit *log, const QString &line);

// Lets the user pick the upstream executable; returns false if cancelled.
// An empty result means "use automatic detection".
bool editProgramLocation(QWidget *parent, const QString &title, const ToolConfig &cfg, QString *newValue);

constexpr const char *kPlaintextWarning =
    "Security: USB/IP is plain text on TCP 3240 (no encryption, no authentication). "
    "Anyone who can reach the server can read the traffic and attach any shared device. "
    "Use only on a trusted, isolated LAN or inside a VPN.";

} // namespace wnusb::ui
