#include "ToolLocator.h"

#include <QFileInfo>
#include <QStandardPaths>

namespace wnusb {

QString ToolLocator::locate(const QString &configured, const QString &envValue, const QString &defaultPath, const QString &exeName) const {
    if (!configured.isEmpty()) return configured;
    if (!envValue.isEmpty()) return envValue;
    if (fileExists && fileExists(defaultPath)) return defaultPath;
    if (pathLookup) {
        const QString found = pathLookup(exeName);
        if (!found.isEmpty()) return found;
    }
    return exeName;
}

ToolLocator ToolLocator::system() {
    return {[](const QString &p) { return QFileInfo(p).isFile(); },
            [](const QString &n) { return QStandardPaths::findExecutable(n); }};
}

VersionMatch compareVersion(const QString &output, const QString &pinned) {
    return output.contains(pinned) ? VersionMatch::Match : VersionMatch::Differs;
}

} // namespace wnusb
