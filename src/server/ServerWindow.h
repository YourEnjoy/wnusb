#pragma once
#include "CommandRunner.h"
#include "CommonUi.h"
#include "I18n.h"
#include "UsbipdClient.h"

#include <QMainWindow>
#include <QPointer>
#include <QTimer>
#include <functional>

class QAction;
class QCheckBox;
class QLabel;
class QMenu;
class QPlainTextEdit;
class QPushButton;
class QTableWidget;

namespace wnusb {

// Server PC window: lists the real USB devices and shares/unshares them via
// usbipd.exe. The real device stays owned by this PC while it is shared; it is
// handed to a client only while that client is attached.
class ServerWindow : public QMainWindow {
    Q_OBJECT
public:
    ServerWindow(ICommandRunner &runner, ui::ToolConfig usbipd,
                 i18n::LanguageController *languages = nullptr, QWidget *parent = nullptr);

    // Replaceable so tests do not block on modal dialogs.
    std::function<void(const QString &title, const QString &message)> errorSink;
    std::function<bool(const QString &title, const QString &message)> confirmSink;

    QTableWidget *table() const { return table_; }
    QString statusText() const;
    QString toolStatusText() const;
    QPlainTextEdit *logView() const { return log_; }

public slots:
    void refresh();         // tool checks + device list
    void refreshDevices();  // device list only
    void shareSelected(bool force);
    void unshareSelected();
    void unshareAll();
    void retranslateUi();

private:
    UsbipdClient client();
    void checkTools();
    void loadDevices(bool announce);
    void applyDevices(const QList<UsbDevice> &devs);
    void updateButtons();
    const UsbDevice *selectedDevice() const;
    void fail(const QString &title, const QString &message);
    void setStatus(const QString &text, bool error);
    void afterOperation(const QString &okMessage, const Outcome &r, const QString &failTitle);
    void editLocation();
    void rebuildMenus();

    LoggingRunner runner_;
    ui::ToolConfig cfg_;
    i18n::LanguageController *languages_ = nullptr;
    QList<UsbDevice> devices_;
    bool busy_ = false;
    bool again_ = false;
    QString toolStatus_;

    QLabel *banner_;
    QLabel *toolLabel_;
    QLabel *statusLabel_;
    QTableWidget *table_;
    QCheckBox *onlySharedBox_;
    QPushButton *refreshBtn_, *shareBtn_, *shareForceBtn_, *unshareBtn_, *unshareAllBtn_;
    QPlainTextEdit *log_;
    QMenu *toolsMenu_ = nullptr;
    QMenu *languageMenu_ = nullptr;
    QAction *locationAction_ = nullptr;
    QTimer autoRefresh_;
};

} // namespace wnusb
