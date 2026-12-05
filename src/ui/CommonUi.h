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
void retranslateSecurityBanner(QLabel *banner);
QPlainTextEdit *makeLogView(QWidget *parent);
void retranslateLogView(QPlainTextEdit *log);
void appendLog(QPlainTextEdit *log, const QString &line);

// Lets the user pick the upstream executable; returns false if cancelled.
// An empty result means "use automatic detection".
bool editProgramLocation(QWidget *parent, const QString &title, const ToolConfig &cfg, QString *newValue);

// English source of the LAN banner; translated with context "wnusb::ui".
const char *plaintextWarning();

} // namespace wnusb::ui
