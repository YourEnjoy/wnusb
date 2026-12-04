#include "Pins.h"
#include "CommandRunner.h"
#include "ServerWindow.h"

#include <QApplication>
#include <QSettings>

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("wnusb"));
    QApplication::setApplicationName(QStringLiteral("wnusb-server"));

    QSettings settings;
    wnusb::ProcessRunner runner;
    wnusb::ui::ToolConfig usbipd;
    usbipd.settingsKey = QStringLiteral("tools/usbipd");
    usbipd.envVar = QStringLiteral("WNUSB_USBIPD_EXE");
    usbipd.defaultPath = QString::fromLatin1(wnusb::pins::kDefaultUsbipdExe);
    usbipd.exeName = QStringLiteral("usbipd.exe");
    usbipd.settings = &settings;

    wnusb::ServerWindow w(runner, usbipd);
    w.show();
    QMetaObject::invokeMethod(&w, &wnusb::ServerWindow::refresh, Qt::QueuedConnection);
    return app.exec();
}
