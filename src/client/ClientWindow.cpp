#include "ClientWindow.h"

#include "Pins.h"
#include "Validate.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>
#include <utility>

namespace wnusb {

namespace {
QTableWidget *makeTable(int columns, const QString &name, QWidget *parent) {
    auto *t = new QTableWidget(0, columns, parent);
    t->setObjectName(name);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->verticalHeader()->setVisible(false);
    t->horizontalHeader()->setStretchLastSection(true);
    return t;
}
void fillRow(QTableWidget *t, const QStringList &cells, int index) {
    const int row = t->rowCount();
    t->insertRow(row);
    for (int c = 0; c < cells.size(); ++c) {
        auto *it = new QTableWidgetItem(cells[c]);
        it->setData(Qt::UserRole, index);
        t->setItem(row, c, it);
    }
}
int selectedIndex(const QTableWidget *t) {
    const auto rows = t->selectionModel()->selectedRows();
    return rows.isEmpty() ? -1 : t->item(rows.first().row(), 0)->data(Qt::UserRole).toInt();
}
} // namespace

ClientWindow::ClientWindow(ICommandRunner &runner, ui::ToolConfig usbip,
                           i18n::LanguageController *languages, QWidget *parent)
    : QMainWindow(parent),
      runner_(runner, [this](const QString &line) { ui::appendLog(log_, line); }),
      cfg_(std::move(usbip)),
      languages_(languages) {
    resize(920, 700);

    errorSink = [this](const QString &t, const QString &m) { QMessageBox::warning(this, t, m); };
    confirmSink = [this](const QString &t, const QString &m) {
        return QMessageBox::question(this, t, m, QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) == QMessageBox::Yes;
    };
    openDeviceManager = [] {
#ifdef Q_OS_WIN
        QProcess::startDetached(QStringLiteral("mmc.exe"), {QStringLiteral("devmgmt.msc")});
#endif
    };

    auto *central = new QWidget(this);
    auto *root = new QVBoxLayout(central);
    banner_ = ui::makeSecurityBanner(central);
    root->addWidget(banner_);

    toolLabel_ = new QLabel(central);
    toolLabel_->setObjectName(QStringLiteral("toolLabel"));
    toolLabel_->setWordWrap(true);
    root->addWidget(toolLabel_);

    hostEdit_ = new QLineEdit(central);
    hostEdit_->setObjectName(QStringLiteral("hostEdit"));
    portSpin_ = new QSpinBox(central);
    portSpin_->setObjectName(QStringLiteral("portSpin"));
    portSpin_->setRange(1024, 65535);
    portSpin_->setValue(pins::kDefaultUsbipPort);
    listBtn_ = new QPushButton(central);
    listBtn_->setObjectName(QStringLiteral("listButton"));
    hostLabel_ = new QLabel(central);
    portLabel_ = new QLabel(central);
    auto *conn = new QHBoxLayout;
    conn->addWidget(hostLabel_);
    conn->addWidget(hostEdit_, 1);
    conn->addWidget(portLabel_);
    conn->addWidget(portSpin_);
    conn->addWidget(listBtn_);
    root->addLayout(conn);

    remote_ = makeTable(3, QStringLiteral("remoteTable"), central);
    remote_->setColumnWidth(0, 70);
    remote_->setColumnWidth(1, 90);
    attached_ = makeTable(5, QStringLiteral("attachedTable"), central);
    attached_->setColumnWidth(0, 50);
    attached_->setColumnWidth(1, 90);
    attached_->setColumnWidth(2, 170);
    attached_->setColumnWidth(3, 200);

    attachBtn_ = new QPushButton(central);
    attachBtn_->setObjectName(QStringLiteral("attachButton"));
    onceBox_ = new QCheckBox(central);
    auto *attachRow = new QHBoxLayout;
    attachRow->addWidget(attachBtn_);
    attachRow->addWidget(onceBox_);
    attachRow->addStretch(1);

    refreshAttachedBtn_ = new QPushButton(central);
    refreshAttachedBtn_->setObjectName(QStringLiteral("refreshButton"));
    detachBtn_ = new QPushButton(central);
    detachBtn_->setObjectName(QStringLiteral("detachButton"));
    detachAllBtn_ = new QPushButton(central);
    detachAllBtn_->setObjectName(QStringLiteral("detachAllButton"));
    deviceMgrBtn_ = new QPushButton(central);
#ifndef Q_OS_WIN
    deviceMgrBtn_->setEnabled(false);
#endif
    auto *detachRow = new QHBoxLayout;
    detachRow->addWidget(refreshAttachedBtn_);
    detachRow->addWidget(detachBtn_);
    detachRow->addWidget(detachAllBtn_);
    detachRow->addStretch(1);
    detachRow->addWidget(deviceMgrBtn_);

    auto *top = new QWidget(central);
    auto *topLay = new QVBoxLayout(top);
    topLay->setContentsMargins(0, 0, 0, 0);
    remoteSectionLabel_ = new QLabel(top);
    topLay->addWidget(remoteSectionLabel_);
    topLay->addWidget(remote_);
    topLay->addLayout(attachRow);
    auto *mid = new QWidget(central);
    auto *midLay = new QVBoxLayout(mid);
    midLay->setContentsMargins(0, 0, 0, 0);
    attachedSectionLabel_ = new QLabel(mid);
    midLay->addWidget(attachedSectionLabel_);
    midLay->addWidget(attached_);
    midLay->addLayout(detachRow);
    log_ = ui::makeLogView(central);

    auto *split = new QSplitter(Qt::Vertical, central);
    split->addWidget(top);
    split->addWidget(mid);
    split->addWidget(log_);
    split->setStretchFactor(0, 2);
    split->setStretchFactor(1, 2);
    split->setStretchFactor(2, 1);
    root->addWidget(split, 1);

    statusLabel_ = new QLabel(central);
    statusLabel_->setObjectName(QStringLiteral("statusLabel"));
    statusLabel_->setWordWrap(true);
    root->addWidget(statusLabel_);
    setCentralWidget(central);

    connect(listBtn_, &QPushButton::clicked, this, &ClientWindow::listRemote);
    connect(hostEdit_, &QLineEdit::returnPressed, this, &ClientWindow::listRemote);
    connect(attachBtn_, &QPushButton::clicked, this, &ClientWindow::attachSelected);
    connect(refreshAttachedBtn_, &QPushButton::clicked, this, &ClientWindow::refreshAttached);
    connect(detachBtn_, &QPushButton::clicked, this, &ClientWindow::detachSelected);
    connect(detachAllBtn_, &QPushButton::clicked, this, &ClientWindow::detachAll);
    connect(deviceMgrBtn_, &QPushButton::clicked, this, [this] { if (openDeviceManager) openDeviceManager(); });
    connect(remote_, &QTableWidget::itemSelectionChanged, this, &ClientWindow::updateButtons);
    connect(attached_, &QTableWidget::itemSelectionChanged, this, &ClientWindow::updateButtons);
    if (languages_) connect(languages_, &i18n::LanguageController::languageChanged, this, &ClientWindow::retranslateUi);

    autoRefresh_.setInterval(5000);
    connect(&autoRefresh_, &QTimer::timeout, this, &ClientWindow::refreshAttached);
    retranslateUi();
    updateButtons();
}

void ClientWindow::rebuildMenus() {
    menuBar()->clear();
    toolsMenu_ = menuBar()->addMenu(tr("&Tools"));
    locationAction_ = toolsMenu_->addAction(tr("usbip location..."), this, &ClientWindow::editLocation);
    stopAttachAction_ = toolsMenu_->addAction(tr("Stop all automatic re-attach attempts"), this, [this] {
        QPointer<ClientWindow> self(this);
        client().stopAttachAll([self](const Outcome &r) {
            if (!self) return;
            if (!r.ok) self->fail(tr("Stop failed"), r.error);
            else self->setStatus(tr("Stopped all automatic re-attach attempts."), false);
        });
    });
    if (languages_) {
        languageMenu_ = i18n::buildLanguageMenu(this, languages_, cfg_.settings);
        menuBar()->addMenu(languageMenu_);
    } else {
        languageMenu_ = nullptr;
    }
}

void ClientWindow::retranslateUi() {
    setWindowTitle(tr("wnusb Client - use USB devices from another PC"));
    ui::retranslateSecurityBanner(banner_);
    ui::retranslateLogView(log_);
    hostLabel_->setText(tr("Server:"));
    portLabel_->setText(tr("Port:"));
    hostEdit_->setPlaceholderText(tr("Server PC address, e.g. 192.168.1.20"));
    listBtn_->setText(tr("List server devices"));
    remote_->setHorizontalHeaderLabels({tr("Bus ID"), tr("VID:PID"), tr("Shared device")});
    attached_->setHorizontalHeaderLabels({tr("Port"), tr("VID:PID"), tr("Speed"), tr("Server / Bus ID"), tr("Attached device")});
    attachBtn_->setText(tr("Attach selected"));
    attachBtn_->setToolTip(tr("usbip attach: Windows then shows a virtual USB device with the real VID/PID and descriptors."));
    onceBox_->setText(tr("Do not retry automatically (--once)"));
    refreshAttachedBtn_->setText(tr("Refresh"));
    detachBtn_->setText(tr("Detach selected"));
    detachAllBtn_->setText(tr("Detach all"));
    deviceMgrBtn_->setText(tr("Open Device Manager"));
    remoteSectionLabel_->setText(tr("Devices shared by the server"));
    attachedSectionLabel_->setText(tr("Devices attached on this PC"));
    statusLabel_->setText(tr("Enter the server address and list its devices."));
    rebuildMenus();
}

QString ClientWindow::host() const { return hostEdit_->text().trimmed(); }
int ClientWindow::tcpPort() const { return portSpin_->value(); }
void ClientWindow::setConnection(const QString &host, int tcpPort) {
    hostEdit_->setText(host);
    if (tcpPort >= portSpin_->minimum() && tcpPort <= portSpin_->maximum()) portSpin_->setValue(tcpPort);
}
QString ClientWindow::statusText() const { return statusLabel_->text(); }
QString ClientWindow::toolStatusText() const { return toolLabel_->text(); }

UsbipClient ClientWindow::client() { return UsbipClient(runner_, cfg_.resolve()); }

void ClientWindow::setStatus(const QString &text, bool error) {
    statusLabel_->setText(text);
    statusLabel_->setStyleSheet(error ? QStringLiteral("color: #b02a37;") : QString());
}

void ClientWindow::fail(const QString &title, const QString &message) {
    setStatus(title + QStringLiteral(": ") + message.section(QLatin1Char('\n'), 0, 0), true);
    ui::appendLog(log_, message);
    if (errorSink) errorSink(title, message);
}

void ClientWindow::updateButtons() {
    attachBtn_->setEnabled(selectedIndex(remote_) >= 0);
    detachBtn_->setEnabled(selectedIndex(attached_) >= 0);
}

void ClientWindow::checkTool() {
    QPointer<ClientWindow> self(this);
    const QString exe = cfg_.resolve();
    toolLabel_->setText(tr("usbip (%1): checking...").arg(exe));
    client().version([self, exe](const Result<QString> &v) {
        if (!self) return;
        QString text;
        if (!v.ok) {
            text = tr("ERROR - usbip not usable: %1").arg(v.error);
        } else if (compareVersion(v.value, QString::fromLatin1(pins::kUsbipVersion)) == VersionMatch::Match) {
            text = tr("OK - %1 (pinned %2). %3").arg(v.value, QString::fromLatin1(pins::kUsbipVersion), exe);
        } else {
            text = tr("WARNING - %1 differs from pinned usbip-win2 %2; commands are only verified against the pin.")
                       .arg(v.value, QString::fromLatin1(pins::kUsbipVersion));
        }
        self->toolLabel_->setText(text);
    });
    refreshAttached();
}

void ClientWindow::listRemote() {
    const QString h = host();
    if (auto e = validate::host(h); !e.isEmpty()) {
        fail(tr("Invalid server"), e);
        return;
    }
    setStatus(tr("Listing devices on %1...").arg(h), false);
    QPointer<ClientWindow> self(this);
    client().listRemote(h, tcpPort(), [self, h](const Result<QList<Exportable>> &r) {
        if (!self) return;
        if (!r.ok) {
            self->fail(tr("Cannot list devices on %1").arg(h), r.error);
            return;
        }
        self->remoteDevices_ = r.value;
        self->remote_->setRowCount(0);
        for (int i = 0; i < r.value.size(); ++i)
            fillRow(self->remote_, {r.value[i].busId, r.value[i].vidPid.isEmpty() ? QStringLiteral("-") : r.value[i].vidPid, r.value[i].description}, i);
        self->setStatus(r.value.isEmpty() ? tr("%1 shares no devices. Share one in the wnusb Server first.").arg(h)
                                          : tr("%1 shares %2 device(s).").arg(h).arg(r.value.size()),
                        false);
        self->updateButtons();
    });
}

void ClientWindow::attachSelected() {
    const int idx = selectedIndex(remote_);
    if (idx < 0 || idx >= remoteDevices_.size()) return;
    const Exportable dev = remoteDevices_[idx];
    const QString h = host();
    setStatus(tr("Attaching %1 from %2...").arg(dev.busId, h), false);
    QPointer<ClientWindow> self(this);
    client().attach(h, tcpPort(), dev.busId, onceBox_->isChecked(), [self, dev, h](const Result<int> &r) {
        if (!self) return;
        if (!r.ok) {
            self->fail(tr("Attach failed"), r.error);
            return;
        }
        self->setStatus(tr("Attached %1 on virtual port %2. Windows should now show the device (see Device Manager).").arg(dev.busId).arg(r.value), false);
        self->refreshAttached();
    });
}

void ClientWindow::refreshAttached() {
    if (attachedBusy_) {
        attachedAgain_ = true;
        return;
    }
    attachedBusy_ = true;
    QPointer<ClientWindow> self(this);
    client().port([self](const Result<QList<Imported>> &r) {
        if (!self) return;
        self->attachedBusy_ = false;
        if (std::exchange(self->attachedAgain_, false))
            QMetaObject::invokeMethod(self, &ClientWindow::refreshAttached, Qt::QueuedConnection);
        if (!r.ok) {
            self->autoRefresh_.stop();
            self->fail(tr("Cannot read attached devices"), r.error);
            return;
        }
        const int keep = selectedIndex(self->attached_) >= 0 ? self->attachedDevices_.value(selectedIndex(self->attached_)).port : -1;
        self->attachedDevices_ = r.value;
        QSignalBlocker block(self->attached_);
        self->attached_->setRowCount(0);
        int selectRow = -1;
        for (int i = 0; i < r.value.size(); ++i) {
            const Imported &d = r.value[i];
            fillRow(self->attached_,
                    {QString::number(d.port), d.vidPid.isEmpty() ? QStringLiteral("-") : d.vidPid, d.speed,
                     d.host.isEmpty() ? QStringLiteral("-") : d.host + QLatin1Char(' ') + d.busId, d.description},
                    i);
            if (d.port == keep) selectRow = i;
        }
        block.unblock();
        if (selectRow >= 0) self->attached_->selectRow(selectRow);
        self->updateButtons();
        if (!self->autoRefresh_.isActive()) self->autoRefresh_.start();
    });
}

void ClientWindow::detachSelected() {
    const int idx = selectedIndex(attached_);
    if (idx < 0 || idx >= attachedDevices_.size()) return;
    const int port = attachedDevices_[idx].port;
    QPointer<ClientWindow> self(this);
    client().detach(port, [self, port](const Outcome &r) {
        if (!self) return;
        if (!r.ok) {
            self->fail(tr("Detach failed"), r.error);
            return;
        }
        self->setStatus(tr("Detached port %1.").arg(port), false);
        self->refreshAttached();
    });
}

void ClientWindow::detachAll() {
    if (confirmSink && !confirmSink(tr("Detach all"), tr("Detach every attached device on this PC?"))) return;
    QPointer<ClientWindow> self(this);
    client().detachAll([self](const Outcome &r) {
        if (!self) return;
        if (!r.ok) {
            self->fail(tr("Detach failed"), r.error);
            return;
        }
        self->setStatus(tr("Detached all devices."), false);
        self->refreshAttached();
    });
}

void ClientWindow::editLocation() {
    QString v;
    if (!ui::editProgramLocation(this, tr("usbip location"), cfg_, &v)) return;
    if (cfg_.settings) cfg_.settings->setValue(cfg_.settingsKey, v);
    checkTool();
}

} // namespace wnusb
