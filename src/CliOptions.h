#pragma once

#include <QString>
#include <QStringList>

enum class LaunchMode {
    Saved,
    Split,
    EditorOnly,
    PreviewOnly
};

enum class LaunchTheme {
    Saved,
    Day,
    Night
};

struct FileTarget {
    QString path;
    int line = 0;
};

struct CliOptions {
    QString filePath;
    int line = 0;
    LaunchMode mode = LaunchMode::Saved;
    LaunchTheme theme = LaunchTheme::Saved;
    bool checkConfig = false;
    bool minimal = false;
    bool showHelp = false;
    bool showVersion = false;
    QString helpText;
    QString errorMessage;
};

struct ConfigCheckResult {
    bool ok = true;
    QString configDir;
    QString settingsFile;
    QStringList info;
    QStringList warnings;
    QStringList errors;

    QString formatReport() const;
};

namespace Cli {

/// Parse "path/to/file.md" or "C:\path\to\file.md:42" safely.
FileTarget parseFileTarget(const QString &arg);

/// Parse command-line arguments (including argv[0]).
CliOptions parseArgs(const QStringList &arguments);

/// Validate settings.ini, referenced themes, and shortcuts.
ConfigCheckResult checkConfig(const QString &configDir = QString());

} // namespace Cli
