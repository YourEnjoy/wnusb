#include "I18n.h"

#include <QAction>
#include <QActionGroup>
#include <QCoreApplication>
#include <QLibraryInfo>
#include <QLocale>
#include <QMenu>
#include <QSettings>

// Must be outside any C++ namespace: Q_INIT_RESOURCE expands to an extern
// qInitResources_i18n() that AUTORCC defines at global scope, and name lookup
// inside a namespace (even anonymous) would not find it.
static void ensureI18nResource() { Q_INIT_RESOURCE(i18n); }

namespace wnusb::i18n {

QString settingsKey() { return QStringLiteral("ui/language"); }

Language fromSettingsValue(const QString &value) {
    if (value == QLatin1String("en")) return Language::English;
    if (value == QLatin1String("zh_CN") || value == QLatin1String("zh")) return Language::ChineseSimplified;
    return Language::System;
}

QString toSettingsValue(Language language) {
    switch (language) {
    case Language::English:
        return QStringLiteral("en");
    case Language::ChineseSimplified:
        return QStringLiteral("zh_CN");
    case Language::System:
    default:
        return QStringLiteral("system");
    }
}

Language resolve(Language preference) {
    if (preference == Language::English) return Language::English;
    if (preference == Language::ChineseSimplified) return Language::ChineseSimplified;
    const QString name = QLocale::system().name(); // e.g. zh_CN, zh_TW, en_US
    if (name.startsWith(QLatin1String("zh"))) return Language::ChineseSimplified;
    return Language::English;
}

QString displayName(Language language) {
    switch (language) {
    case Language::English:
        return QStringLiteral("English");
    case Language::ChineseSimplified:
        return QStringLiteral("简体中文");
    case Language::System:
    default:
        return QCoreApplication::translate("wnusb::i18n", "Follow system");
    }
}

LanguageController::LanguageController(QObject *parent) : QObject(parent) {
    // wnusb_ui is a static library; without this the embedded .qm can be dropped
    // by the linker when nothing else references the AUTORCC object file.
    ensureI18nResource();
}

void LanguageController::install(QSettings *settings) {
    Language pref = Language::System;
    if (settings) pref = fromSettingsValue(settings->value(settingsKey()).toString());
    apply(pref);
}

void LanguageController::setPreference(Language preference, QSettings *settings) {
    if (settings) settings->setValue(settingsKey(), toSettingsValue(preference));
    apply(preference);
    emit languageChanged();
}

void LanguageController::apply(Language preference) {
    preference_ = preference;
    const Language concrete = resolve(preference);

    QCoreApplication::removeTranslator(&appTranslator_);
    QCoreApplication::removeTranslator(&qtTranslator_);
    loadAppTranslator(concrete);
    loadQtTranslator(concrete);
    active_ = concrete;
}

bool LanguageController::loadAppTranslator(Language concrete) {
    if (concrete == Language::English) return true; // English is the source language
    const QString path = QStringLiteral(":/i18n/wnusb_zh_CN.qm");
    if (!appTranslator_.load(path)) return false;
    return QCoreApplication::installTranslator(&appTranslator_);
}

bool LanguageController::loadQtTranslator(Language concrete) {
    if (concrete == Language::English) return true;
    // Prefer the QM next to the app (windeployqt --translations), then the Qt kit.
    const QStringList roots = {
        QCoreApplication::applicationDirPath() + QStringLiteral("/translations"),
        QLibraryInfo::path(QLibraryInfo::TranslationsPath),
    };
    for (const QString &root : roots) {
        if (qtTranslator_.load(QStringLiteral("qtbase_zh_CN"), root) ||
            qtTranslator_.load(QStringLiteral("qt_zh_CN"), root)) {
            return QCoreApplication::installTranslator(&qtTranslator_);
        }
    }
    return false;
}

QMenu *buildLanguageMenu(QWidget *parent, LanguageController *controller, QSettings *settings) {
    auto *menu = new QMenu(QCoreApplication::translate("wnusb::i18n", "&Language"), parent);
    auto *group = new QActionGroup(menu);
    group->setExclusive(true);
    const auto add = [&](Language lang) {
        auto *a = menu->addAction(displayName(lang));
        a->setCheckable(true);
        a->setChecked(controller && controller->preference() == lang);
        group->addAction(a);
        QObject::connect(a, &QAction::triggered, parent, [controller, settings, lang] {
            if (controller) controller->setPreference(lang, settings);
        });
    };
    add(Language::System);
    add(Language::English);
    add(Language::ChineseSimplified);
    return menu;
}

} // namespace wnusb::i18n
