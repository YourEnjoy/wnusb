#pragma once
#include "CommandRunner.h"
#include "CommonUi.h"
#include "I18n.h"
#include "UsbipClient.h"

#include <QMainWindow>
#include <QPointer>
#include <QTimer>
#include <functional>

class QAction;
class QCheckBox;
class QLabel;
class QLineEdit;
class QMenu;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;

namespace wnusb {

// Client PC window: lists the devices a server shares, attaches them through
// usbip-win2 (Windows then shows a virtual USB device with the real VID/PID and
// descriptors) and detaches them again.
class ClientWindow : public QMainWindow {
    Q_OBJECT
public:
    ClientWindow(ICommandRunner &runner, ui::ToolConfig usbip,
                 i18n::LanguageController *languages = nullptr, QWidget *parent = nullptr);

    std::function<void(const QString &title, const QString &message)> errorSink;
    std::function<bool(const QString &title, const QString &message)> confirmSink;
    std::function<void()> openDeviceManager; // replaced in tests

    QString host() const;
    int tcpPort() const;
    void setConnection(const QString &host, int tcpPort);

    QTableWidget *remoteTable() const { return remote_; }
    QTableWidget *attachedTable() const { return attached_; }
    QString statusText() const;
    QString toolStatusText() const;
    QPlainTextEdit *logView() const { return log_; }

public slots:
    void checkTool();
    void listRemote();
    void attachSelected();
    void refreshAttached();
    void detachSelected();
    void detachAll();
    void retranslateUi();

private:
    UsbipClient client();
    void fail(const QString &title, const QString &message);
    void setStatus(const QString &text, bool error);
    void updateButtons();
    void editLocation();
    void rebuildMenus();

    LoggingRunner runner_;
    ui::ToolConfig cfg_;
    i18n::LanguageController *languages_ = nullptr;
    QList<Exportable> remoteDevices_;
    QList<Imported> attachedDevices_;
    bool attachedBusy_ = false;
    bool attachedAgain_ = false;

    QLabel *banner_;
    QLabel *hostLabel_;
    QLabel *portLabel_;
    QLabel *remoteSectionLabel_;
    QLabel *attachedSectionLabel_;
    QLineEdit *hostEdit_;
    QSpinBox *portSpin_;
    QCheckBox *onceBox_;
    QLabel *toolLabel_;
    QLabel *statusLabel_;
    QTableWidget *remote_;
    QTableWidget *attached_;
    QPushButton *listBtn_, *attachBtn_, *refreshAttachedBtn_, *detachBtn_, *detachAllBtn_, *deviceMgrBtn_;
    QPlainTextEdit *log_;
    QMenu *toolsMenu_ = nullptr;
    QMenu *languageMenu_ = nullptr;
    QAction *locationAction_ = nullptr;
    QAction *stopAttachAction_ = nullptr;
    QTimer autoRefresh_;
};

} // namespace wnusb
