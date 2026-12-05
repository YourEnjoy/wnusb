#include "ServerWindow.h"

#include "Pins.h"

#include <QAction>
#include <QCheckBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>
#include <utility>

namespace wnusb {

namespace {
enum Column { ColBus, ColVidPid, ColState, ColClient, ColDescription, ColCount };
}

ServerWindow::ServerWindow(ICommandRunner &runner, ui::ToolConfig usbipd,
                           i18n::LanguageController *languages, QWidget *parent)
    : QMainWindow(parent),
      runner_(runner, [this](const QString &line) { ui::appendLog(log_, line); }),
      cfg_(std::move(usbipd)),
      languages_(languages) {
    resize(900, 640);

    errorSink = [this](const QString &t, const QString &m) { QMessageBox::warning(this, t, m); };
    confirmSink = [this](const QString &t, const QString &m) {
        return QMessageBox::question(this, t, m, QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) == QMessageBox::Yes;
    };

    auto *central = new QWidget(this);
    auto *root = new QVBoxLayout(central);
    banner_ = ui::makeSecurityBanner(central);
    root->addWidget(banner_);

    toolLabel_ = new QLabel(central);
    toolLabel_->setObjectName(QStringLiteral("toolLabel"));
    toolLabel_->setWordWrap(true);
    statusLabel_ = new QLabel(central);
    statusLabel_->setObjectName(QStringLiteral("statusLabel"));
    statusLabel_->setWordWrap(true);
    root->addWidget(toolLabel_);

    table_ = new QTableWidget(0, ColCount, central);
    table_->setObjectName(QStringLiteral("deviceTable"));
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->verticalHeader()->setVisible(false);
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->setColumnWidth(ColBus, 70);
    table_->setColumnWidth(ColVidPid, 90);
    table_->setColumnWidth(ColState, 130);
    table_->setColumnWidth(ColClient, 130);

    log_ = ui::makeLogView(central);
    auto *split = new QSplitter(Qt::Vertical, central);
    split->addWidget(table_);
    split->addWidget(log_);
    split->setStretchFactor(0, 3);
    split->setStretchFactor(1, 1);
    root->addWidget(split, 1);

    refreshBtn_ = new QPushButton(central);
    refreshBtn_->setObjectName(QStringLiteral("refreshButton"));
    shareBtn_ = new QPushButton(central);
    shareBtn_->setObjectName(QStringLiteral("shareButton"));
    shareForceBtn_ = new QPushButton(central);
    shareForceBtn_->setObjectName(QStringLiteral("shareforceButton"));
    unshareBtn_ = new QPushButton(central);
    unshareBtn_->setObjectName(QStringLiteral("unshareButton"));
    unshareAllBtn_ = new QPushButton(central);
    unshareAllBtn_->setObjectName(QStringLiteral("unshareallButton"));
    onlySharedBox_ = new QCheckBox(central);
    auto *buttons = new QHBoxLayout;
    buttons->addWidget(refreshBtn_);
    buttons->addWidget(shareBtn_);
    buttons->addWidget(shareForceBtn_);
    buttons->addWidget(unshareBtn_);
    buttons->addWidget(unshareAllBtn_);
    buttons->addStretch(1);
    buttons->addWidget(onlySharedBox_);
    root->addLayout(buttons);
    root->addWidget(statusLabel_);
    setCentralWidget(central);

    connect(refreshBtn_, &QPushButton::clicked, this, &ServerWindow::refresh);
    connect(shareBtn_, &QPushButton::clicked, this, [this] { shareSelected(false); });
    connect(shareForceBtn_, &QPushButton::clicked, this, [this] { shareSelected(true); });
    connect(unshareBtn_, &QPushButton::clicked, this, &ServerWindow::unshareSelected);
    connect(unshareAllBtn_, &QPushButton::clicked, this, &ServerWindow::unshareAll);
    connect(table_, &QTableWidget::itemSelectionChanged, this, &ServerWindow::updateButtons);
    connect(onlySharedBox_, &QCheckBox::toggled, this, [this] { applyDevices(devices_); });
    if (languages_) connect(languages_, &i18n::LanguageController::languageChanged, this, &ServerWindow::retranslateUi);

    autoRefresh_.setInterval(5000);
    connect(&autoRefresh_, &QTimer::timeout, this, &ServerWindow::refreshDevices);
    retranslateUi();
    updateButtons();
}

void ServerWindow::rebuildMenus() {
    menuBar()->clear();
    toolsMenu_ = menuBar()->addMenu(tr("&Tools"));
    locationAction_ = toolsMenu_->addAction(tr("usbipd location..."), this, &ServerWindow::editLocation);
    if (languages_) {
        languageMenu_ = i18n::buildLanguageMenu(this, languages_, cfg_.settings);
        menuBar()->addMenu(languageMenu_);
    } else {
        languageMenu_ = nullptr;
    }
}

void ServerWindow::retranslateUi() {
    setWindowTitle(tr("wnusb Server - share USB devices"));
    ui::retranslateSecurityBanner(banner_);
    ui::retranslateLogView(log_);
    statusLabel_->setText(tr("Ready."));
    table_->setHorizontalHeaderLabels({tr("Bus ID"), tr("VID:PID"), tr("State"), tr("Attached client"), tr("Device")});
    refreshBtn_->setText(tr("Refresh"));
    shareBtn_->setText(tr("Share"));
    shareBtn_->setToolTip(tr("usbipd bind --busid <id>: the device stays usable on this PC until a client attaches it."));
    shareForceBtn_->setText(tr("Share (force)"));
    shareForceBtn_->setToolTip(tr("usbipd bind --force: this PC cannot use the device at all. Only if plain Share fails."));
    unshareBtn_->setText(tr("Unshare"));
    unshareAllBtn_->setText(tr("Unshare all"));
    unshareAllBtn_->setToolTip(tr("Also removes shared devices that are currently unplugged."));
    onlySharedBox_->setText(tr("Only shared / attached"));
    rebuildMenus();
    applyDevices(devices_);
    if (!toolStatus_.isEmpty()) checkTools();
}

QString ServerWindow::statusText() const { return statusLabel_->text(); }
QString ServerWindow::toolStatusText() const { return toolLabel_->text(); }

UsbipdClient ServerWindow::client() { return UsbipdClient(runner_, cfg_.resolve()); }

void ServerWindow::setStatus(const QString &text, bool error) {
    statusLabel_->setText(text);
    statusLabel_->setStyleSheet(error ? QStringLiteral("color: #b02a37;") : QString());
}

void ServerWindow::fail(const QString &title, const QString &message) {
    setStatus(title + QStringLiteral(": ") + message.section(QLatin1Char('\n'), 0, 0), true);
    ui::appendLog(log_, message);
    if (errorSink) errorSink(title, message);
}

void ServerWindow::refresh() {
    checkTools();
    refreshDevices();
}

void ServerWindow::checkTools() {
    QPointer<ServerWindow> self(this);
    const QString exe = cfg_.resolve();
    toolStatus_ = tr("usbipd (%1): checking...").arg(exe);
    toolLabel_->setText(toolStatus_);
    client().version([self, exe](const Result<QString> &v) {
        if (!self) return;
        QString text;
        if (!v.ok) {
            text = tr("ERROR - usbipd not usable: %1").arg(v.error);
        } else if (compareVersion(v.value, QString::fromLatin1(pins::kUsbipdVersion)) == VersionMatch::Match) {
            text = tr("OK - %1 (pinned %2). %3").arg(v.value, QString::fromLatin1(pins::kUsbipdVersion), exe);
        } else {
            text = tr("WARNING - %1 differs from pinned usbipd-win %2; commands are only verified against the pin.")
                       .arg(v.value, QString::fromLatin1(pins::kUsbipdVersion));
        }
        self->toolStatus_ = text;
        self->client().serviceRunning([self, text](const Result<bool> &s) {
            if (!self) return;
            QString full = text + QStringLiteral("\n");
            if (!s.ok) full += tr("Service: unknown (%1)").arg(s.error.section(QLatin1Char('\n'), 0, 0));
            else if (s.value) full += tr("Service usbipd: running (TCP %1).").arg(pins::kDefaultUsbipPort);
            else full += tr("Service usbipd: NOT running. Reboot after installing usbipd-win, or run `net start usbipd` as administrator.");
            self->toolLabel_->setText(full);
        });
    });
}

void ServerWindow::refreshDevices() { loadDevices(true); }

void ServerWindow::loadDevices(bool announce) {
    if (busy_) {
        again_ = true;
        return;
    }
    busy_ = true;
    QPointer<ServerWindow> self(this);
    client().list([self, announce](const Result<QList<UsbDevice>> &r) {
        if (!self) return;
        self->busy_ = false;
        const bool again = std::exchange(self->again_, false);
        if (again) QMetaObject::invokeMethod(self, &ServerWindow::refreshDevices, Qt::QueuedConnection);
        if (!r.ok) {
            self->autoRefresh_.stop();
            self->fail(tr("Cannot list devices"), r.error);
            return;
        }
        self->applyDevices(r.value);
        if (announce) self->setStatus(tr("%1 USB device(s).").arg(r.value.size()), false);
        if (!self->autoRefresh_.isActive()) self->autoRefresh_.start();
    });
}

void ServerWindow::applyDevices(const QList<UsbDevice> &devs) {
    devices_ = devs;
    const QString keepBus = selectedDevice() ? selectedDevice()->busId : QString();
    const QString keepGuid = selectedDevice() ? selectedDevice()->persistedGuid : QString();
    QSignalBlocker block(table_);
    table_->setRowCount(0);
    int selectRow = -1;
    for (int i = 0; i < devs.size(); ++i) {
        const UsbDevice &d = devs[i];
        if (onlySharedBox_->isChecked() && !d.shared() && !d.attached()) continue;
        const int row = table_->rowCount();
        table_->insertRow(row);
        const auto set = [&](int col, const QString &text) {
            auto *it = new QTableWidgetItem(text);
            it->setData(Qt::UserRole, i);
            table_->setItem(row, col, it);
        };
        set(ColBus, d.connected() && d.bindable() ? d.busId : QStringLiteral("-"));
        set(ColVidPid, d.vidPid.isEmpty() ? QStringLiteral("-") : d.vidPid);
        set(ColState, d.state());
        set(ColClient, d.clientIp.isEmpty() ? QStringLiteral("-") : d.clientIp);
        set(ColDescription, d.description);
        if (selectRow < 0 && ((!keepBus.isEmpty() && d.busId == keepBus) || (keepBus.isEmpty() && !keepGuid.isEmpty() && d.persistedGuid == keepGuid)))
            selectRow = row;
    }
    block.unblock();
    if (selectRow >= 0) table_->selectRow(selectRow);
    updateButtons();
}

const UsbDevice *ServerWindow::selectedDevice() const {
    const auto rows = table_->selectionModel()->selectedRows();
    if (rows.isEmpty()) return nullptr;
    const int idx = table_->item(rows.first().row(), 0)->data(Qt::UserRole).toInt();
    return (idx >= 0 && idx < devices_.size()) ? &devices_[idx] : nullptr;
}

void ServerWindow::updateButtons() {
    const UsbDevice *d = selectedDevice();
    const bool canShare = d && d->bindable() && !d->shared();
    shareBtn_->setEnabled(canShare);
    shareForceBtn_->setEnabled(canShare);
    unshareBtn_->setEnabled(d && d->shared() && d->connected());
    unshareAllBtn_->setEnabled(true);
}

void ServerWindow::afterOperation(const QString &okMessage, const Outcome &r, const QString &failTitle) {
    if (!r.ok) {
        fail(failTitle, r.error);
    } else {
        setStatus(okMessage, false);
    }
    loadDevices(false);
}

void ServerWindow::shareSelected(bool force) {
    const UsbDevice *d = selectedDevice();
    if (!d || !d->bindable() || d->shared()) return;
    const QString busId = d->busId;
    const QString name = d->description;
    if (confirmSink && !confirmSink(tr("Share device"),
            tr("Share \"%1\" (%2)?\n\nClients on your local subnet will be able to attach it over unencrypted, unauthenticated USB/IP "
               "(TCP 3240).%3")
                .arg(name, busId, force ? tr("\n\nForced share: this PC cannot use the device at all until you unshare it.") : QString())))
        return;
    QPointer<ServerWindow> self(this);
    client().bind(busId, force, [self, busId](const Outcome &r) {
        if (!self) return;
        self->afterOperation(tr("Shared %1. Attach it from the client PC.").arg(busId), r, tr("Share failed"));
    });
}

void ServerWindow::unshareSelected() {
    const UsbDevice *d = selectedDevice();
    if (!d || !d->shared() || !d->connected()) return;
    const QString busId = d->busId;
    if (d->attached() && confirmSink &&
        !confirmSink(tr("Unshare device"), tr("%1 is attached to %2. The client will see a surprise removal. Unshare anyway?").arg(busId, d->clientIp)))
        return;
    QPointer<ServerWindow> self(this);
    client().unbind(busId, [self, busId](const Outcome &r) {
        if (!self) return;
        self->afterOperation(tr("Unshared %1; this PC owns the device again.").arg(busId), r, tr("Unshare failed"));
    });
}

void ServerWindow::unshareAll() {
    if (confirmSink && !confirmSink(tr("Unshare all"), tr("Stop sharing every device? Attached clients will see a surprise removal.")))
        return;
    QPointer<ServerWindow> self(this);
    client().unbindAll([self](const Outcome &r) {
        if (!self) return;
        self->afterOperation(tr("Stopped sharing all devices."), r, tr("Unshare failed"));
    });
}

void ServerWindow::editLocation() {
    QString v;
    if (!ui::editProgramLocation(this, tr("usbipd location"), cfg_, &v)) return;
    if (cfg_.settings) cfg_.settings->setValue(cfg_.settingsKey, v);
    refresh();
}

} // namespace wnusb
