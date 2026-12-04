#pragma once
#include <QString>
#include <functional>

namespace wnusb {

// Resolves where an upstream executable lives. Order: user setting, then the
// environment variable, then the upstream default install path (if it exists),
// then the bare file name (found through PATH when started).
struct ToolLocator {
    std::function<bool(const QString &)> fileExists;
    std::function<QString(const QString &)> pathLookup; // returns full path or empty

    QString locate(const QString &configured, const QString &envValue, const QString &defaultPath, const QString &exeName) const;
    static ToolLocator system();
};

// Compares the text printed by an upstream tool with the pinned version.
enum class VersionMatch { Match, Differs };
VersionMatch compareVersion(const QString &output, const QString &pinned);

} // namespace wnusb
