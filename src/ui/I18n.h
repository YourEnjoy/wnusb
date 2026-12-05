#pragma once

#include <QObject>
#include <QString>
#include <QTranslator>

class QMenu;
class QSettings;
class QWidget;

namespace wnusb::i18n {

// Persisted under QSettings key "ui/language".
// "system" (default) follows the OS locale; "en" and "zh_CN" force a language.
enum class Language { System, English, ChineseSimplified };

QString settingsKey();
Language fromSettingsValue(const QString &value);
QString toSettingsValue(Language language);
Language resolve(Language preference); // System -> concrete language from QLocale
QString displayName(Language language); // menu label (native where useful)

// Owns the installed QTranslators for the process. Call install() once at
// start-up (before creating windows) and again when the user picks a language.
class LanguageController : public QObject {
    Q_OBJECT
public:
    explicit LanguageController(QObject *parent = nullptr);

    Language preference() const { return preference_; }
    Language active() const { return active_; }

    // Loads preference from settings (or System if unset), installs translators.
    void install(QSettings *settings);

    // Persists the choice, reloads translators and emits languageChanged().
    void setPreference(Language preference, QSettings *settings);

signals:
    void languageChanged();

private:
    void apply(Language preference);
    bool loadAppTranslator(Language concrete);
    bool loadQtTranslator(Language concrete);

    Language preference_ = Language::System;
    Language active_ = Language::English;
    QTranslator appTranslator_;
    QTranslator qtTranslator_;
};

// Builds (or rebuilds) a Language menu with Follow system / English / 简体中文.
QMenu *buildLanguageMenu(QWidget *parent, LanguageController *controller, QSettings *settings);

} // namespace wnusb::i18n
