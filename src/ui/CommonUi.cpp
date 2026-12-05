#include "CommonUi.h"

#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <QDateTime>

namespace wnusb::ui {

namespace {
const char kPlaintextWarning[] = QT_TRANSLATE_NOOP(
    "wnusb::ui",
    "Security: USB/IP is plain text on TCP 3240 (no encryption, no authentication). "
    "Anyone who can reach the server can read the traffic and attach any shared device. "
    "Use only on a trusted, isolated LAN or inside a VPN.");
}

const char *plaintextWarning() { return kPlaintextWarning; }

QString ToolConfig::configured() const {
    return settings ? settings->value(settingsKey).toString() : QString();
}

QString ToolConfig::resolve() const {
    return locator.locate(configured(), qEnvironmentVariable(envVar.toUtf8().constData()), defaultPath, exeName);
}

QLabel *makeSecurityBanner(QWidget *parent) {
    auto *l = new QLabel(QCoreApplication::translate("wnusb::ui", kPlaintextWarning), parent);
    l->setObjectName(QStringLiteral("securityBanner"));
    l->setWordWrap(true);
    l->setStyleSheet(QStringLiteral("QLabel { background: #fff3cd; color: #664d03; border: 1px solid #ffda6a; padding: 6px; }"));
    return l;
}

void retranslateSecurityBanner(QLabel *banner) {
    if (banner) banner->setText(QCoreApplication::translate("wnusb::ui", kPlaintextWarning));
}

void retranslateLogView(QPlainTextEdit *log) {
    if (log) log->setPlaceholderText(QObject::tr("Commands run by this app and their results appear here."));
}

QPlainTextEdit *makeLogView(QWidget *parent) {
    auto *log = new QPlainTextEdit(parent);
    log->setObjectName(QStringLiteral("logView"));
    log->setReadOnly(true);
    log->setMaximumBlockCount(2000);
    log->setPlaceholderText(QObject::tr("Commands run by this app and their results appear here."));
    return log;
}

void appendLog(QPlainTextEdit *log, const QString &line) {
    log->appendPlainText(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss ")) + line);
}

bool editProgramLocation(QWidget *parent, const QString &title, const ToolConfig &cfg, QString *newValue) {
    QDialog dlg(parent);
    dlg.setWindowTitle(title);
    auto *edit = new QLineEdit(cfg.configured(), &dlg);
    edit->setPlaceholderText(QObject::tr("Automatic (currently: %1)").arg(cfg.resolve()));
    auto *browse = new QPushButton(QObject::tr("Browse..."), &dlg);
    QObject::connect(browse, &QPushButton::clicked, &dlg, [&] {
        const QString f = QFileDialog::getOpenFileName(&dlg, title, edit->text(), QObject::tr("Programs (*.exe);;All files (*)"));
        if (!f.isEmpty()) edit->setText(f);
    });
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    auto *row = new QHBoxLayout;
    row->addWidget(edit, 1);
    row->addWidget(browse);
    auto *lay = new QVBoxLayout(&dlg);
    lay->addWidget(new QLabel(QObject::tr("Full path of %1. Leave empty for automatic detection.").arg(cfg.exeName), &dlg));
    lay->addLayout(row);
    lay->addWidget(buttons);
    dlg.setMinimumWidth(520);
    if (dlg.exec() != QDialog::Accepted) return false;
    *newValue = edit->text().trimmed();
    return true;
}

} // namespace wnusb::ui
