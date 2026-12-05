#include "ClientWindow.h"
#include "I18n.h"
#include "Pins.h"
#include "CommandRunner.h"

#include <QApplication>
#include <QSettings>

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("wnusb"));
    QApplication::setApplicationName(QStringLiteral("wnusb-client"));

    QSettings settings;
    wnusb::i18n::LanguageController languages;
    languages.install(&settings);

    wnusb::ProcessRunner runner;
    wnusb::ui::ToolConfig usbip;
    usbip.settingsKey = QStringLiteral("tools/usbip");
    usbip.envVar = QStringLiteral("WNUSB_USBIP_EXE");
    usbip.defaultPath = QString::fromLatin1(wnusb::pins::kDefaultUsbipExe);
    usbip.exeName = QStringLiteral("usbip.exe");
    usbip.settings = &settings;

    wnusb::ClientWindow w(runner, usbip, &languages);
    w.setConnection(settings.value(QStringLiteral("connection/host")).toString(),
                    settings.value(QStringLiteral("connection/port"), wnusb::pins::kDefaultUsbipPort).toInt());
    QObject::connect(&app, &QApplication::aboutToQuit, [&] {
        settings.setValue(QStringLiteral("connection/host"), w.host());
        settings.setValue(QStringLiteral("connection/port"), w.tcpPort());
    });
    w.show();
    QMetaObject::invokeMethod(&w, &wnusb::ClientWindow::checkTool, Qt::QueuedConnection);
    return app.exec();
}
