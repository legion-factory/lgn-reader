#include "CliOptions.h"
#include "Preferences.h"
#include "ThemeParser.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QKeySequence>
#include <QMap>
#include <QSettings>

QString ConfigCheckResult::formatReport() const
{
    QStringList lines;
    lines << QStringLiteral("LgnReader Config Check: %1").arg(ok ? QStringLiteral("OK") : QStringLiteral("FAILED"));
    lines << QStringLiteral("  Config dir:    %1").arg(configDir);
    lines << QStringLiteral("  Settings file: %1").arg(settingsFile);
    for (const QString &line : info)
        lines << QStringLiteral("  [INFO] %1").arg(line);
    for (const QString &line : warnings)
        lines << QStringLiteral("  [WARN] %1").arg(line);
    for (const QString &line : errors)
        lines << QStringLiteral("  [ERR]  %1").arg(line);
    return lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
}

namespace Cli {

FileTarget parseFileTarget(const QString &arg)
{
    FileTarget target;
    target.path = arg;
    target.line = 0;

    int colonIdx = arg.lastIndexOf(QLatin1Char(':'));
    // Avoid splitting on Windows drive letter like "C:" (index 1)
    if (colonIdx <= 1)
        return target;

    QString suffix = arg.mid(colonIdx + 1);
    if (suffix.isEmpty())
        return target;

    bool allDigits = true;
    for (QChar ch : suffix) {
        if (!ch.isDigit()) {
            allDigits = false;
            break;
        }
    }
    if (!allDigits)
        return target;

    bool ok = false;
    int lineNum = suffix.toInt(&ok);
    if (ok && lineNum > 0) {
        target.path = arg.left(colonIdx);
        target.line = lineNum;
    }
    return target;
}

CliOptions parseArgs(const QStringList &arguments)
{
    CliOptions opts;
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("LgnReader — AI-native Markdown reader & editor"));
    QCommandLineOption helpOpt = parser.addHelpOption();
    QCommandLineOption versionOpt = parser.addVersionOption();

    QCommandLineOption modeOpt(
        QStringList{QStringLiteral("m"), QStringLiteral("mode")},
        QStringLiteral("Initial pane layout: preview, editor, or split."),
        QStringLiteral("mode"));
    QCommandLineOption lineOpt(
        QStringList{QStringLiteral("l"), QStringLiteral("line")},
        QStringLiteral("Scroll to 1-based line number after opening file."),
        QStringLiteral("number"));
    QCommandLineOption checkConfigOpt(
        QStringLiteral("check-config"),
        QStringLiteral("Validate settings.ini and themes, then exit (0 = ok, 1 = error)."));

    parser.addOption(modeOpt);
    parser.addOption(lineOpt);
    parser.addOption(checkConfigOpt);
    QCommandLineOption minimalOpt(
        QStringLiteral("minimal"),
        QStringLiteral("Hide menus, toolbar, and status bar for this launch."));
    QCommandLineOption themeOpt(
        QStringList{QStringLiteral("t"), QStringLiteral("theme")},
        QStringLiteral("Apply configured Day or Night theme pair on launch: day or night."),
        QStringLiteral("day|night"));
    parser.addOption(minimalOpt);
    parser.addOption(themeOpt);
    parser.addPositionalArgument(
        QStringLiteral("file"),
        QStringLiteral("Markdown file to open (supports file.md:LINE)."),
        QStringLiteral("[file[:line]]"));

    if (!parser.parse(arguments)) {
        opts.errorMessage = parser.errorText();
        return opts;
    }

    if (parser.isSet(helpOpt)) {
        opts.showHelp = true;
        opts.helpText = parser.helpText();
        return opts;
    }

    if (parser.isSet(versionOpt)) {
        opts.showVersion = true;
        return opts;
    }

    opts.checkConfig = parser.isSet(checkConfigOpt);
    opts.minimal = parser.isSet(minimalOpt);

    if (parser.isSet(themeOpt)) {
        QString themeStr = parser.value(themeOpt).trimmed().toLower();
        if (themeStr == QStringLiteral("day")) {
            opts.theme = LaunchTheme::Day;
        } else if (themeStr == QStringLiteral("night")) {
            opts.theme = LaunchTheme::Night;
        } else {
            opts.errorMessage = QStringLiteral("Invalid --theme value '%1'. Expected: day or night.")
                .arg(themeStr);
            return opts;
        }
    }

    if (parser.isSet(modeOpt)) {
        QString modeStr = parser.value(modeOpt).trimmed().toLower();
        if (modeStr == QStringLiteral("preview")) {
            opts.mode = LaunchMode::PreviewOnly;
        } else if (modeStr == QStringLiteral("editor")) {
            opts.mode = LaunchMode::EditorOnly;
        } else if (modeStr == QStringLiteral("split")) {
            opts.mode = LaunchMode::Split;
        } else {
            opts.errorMessage = QStringLiteral("Invalid --mode value '%1'. Expected: preview, editor, or split.")
                .arg(modeStr);
            return opts;
        }
    }

    const QStringList positional = parser.positionalArguments();
    if (!positional.isEmpty()) {
        FileTarget target = parseFileTarget(positional.first());
        opts.filePath = target.path;
        opts.line = target.line;
    }

    if (parser.isSet(lineOpt)) {
        bool ok = false;
        int lineNum = parser.value(lineOpt).toInt(&ok);
        if (!ok || lineNum <= 0) {
            opts.errorMessage = QStringLiteral("Invalid --line value '%1'. Expected a positive integer.")
                .arg(parser.value(lineOpt));
            return opts;
        }
        opts.line = lineNum;
    }

    return opts;
}

ConfigCheckResult checkConfig(const QString &configDirArg)
{
    ConfigCheckResult res;
    QString cfgDir = configDirArg.isEmpty() ? Preferences::resolveConfigDir() : configDirArg;
    res.configDir = cfgDir;
    res.settingsFile = QDir(cfgDir).filePath(QStringLiteral("settings.ini"));

    if (QFileInfo::exists(res.settingsFile)) {
        QSettings probe(res.settingsFile, QSettings::IniFormat);
        probe.sync();
        if (probe.status() != QSettings::NoError) {
            res.ok = false;
            res.errors << QStringLiteral("Failed to parse settings.ini (QSettings status %1).")
                              .arg(static_cast<int>(probe.status()));
        } else {
            res.info << QStringLiteral("settings.ini parsed successfully.");
        }
    } else {
        res.info << QStringLiteral("settings.ini does not exist yet (defaults will be used).");
    }

    Preferences prefs(cfgDir);

    // Check general/showWelcome boolean validity if explicitly set in settings.ini
    if (QFileInfo::exists(res.settingsFile)) {
        QSettings probe(res.settingsFile, QSettings::IniFormat);
        QString welcomeKey;
        if (probe.contains(QStringLiteral("general/showWelcome")))
            welcomeKey = QStringLiteral("general/showWelcome");
        else if (probe.contains(QStringLiteral("showWelcome")))
            welcomeKey = QStringLiteral("showWelcome");
        if (!welcomeKey.isEmpty()) {
            const QString raw = probe.value(welcomeKey).toString().trimmed().toLower();
            if (raw != QStringLiteral("true") && raw != QStringLiteral("false") &&
                raw != QStringLiteral("1") && raw != QStringLiteral("0")) {
                res.ok = false;
                res.errors << QStringLiteral("general/showWelcome has invalid boolean value '%1' (expected true or false).")
                                  .arg(probe.value(welcomeKey).toString());
            }
        }
    }
    res.info << QStringLiteral("Welcome document on startup (general/showWelcome): %1")
                    .arg(prefs.generalShowWelcome() ? QStringLiteral("enabled") : QStringLiteral("disabled"));

    // Check editor theme
    QString edTheme = prefs.editorStyleName();
    QString edPath = Preferences::resolveEditorThemePath(edTheme, cfgDir);
    if (edPath.isEmpty() || !QFile::exists(edPath)) {
        res.ok = false;
        res.errors << QStringLiteral("Editor theme '%1' not found in custom themes or built-in resources.")
                          .arg(edTheme);
    } else {
        EditorTheme parsed = EditorTheme::load(edPath);
        if (!parsed.background.isValid() || !parsed.foreground.isValid()) {
            res.ok = false;
            res.errors << QStringLiteral("Editor theme '%1' (%2) could not be parsed cleanly.")
                              .arg(edTheme, edPath);
        } else {
            res.info << QStringLiteral("Editor theme '%1' -> %2").arg(edTheme, edPath);
        }
    }

    // Check preview CSS theme
    QString pvTheme = prefs.htmlStyleName();
    QString pvPath = Preferences::resolvePreviewThemePath(pvTheme, cfgDir);
    if (pvPath.isEmpty() || !QFile::exists(pvPath)) {
        res.ok = false;
        res.errors << QStringLiteral("Preview CSS theme '%1' not found in custom themes or built-in resources.")
                          .arg(pvTheme);
    } else {
        QFile f(pvPath);
        if (!f.open(QIODevice::ReadOnly) || f.size() == 0) {
            res.ok = false;
            res.errors << QStringLiteral("Preview CSS theme '%1' (%2) is unreadable or empty.")
                              .arg(pvTheme, pvPath);
        } else {
            res.info << QStringLiteral("Preview theme '%1' -> %2").arg(pvTheme, pvPath);
        }
    }

    // Check Day/Night theme pairs
    const QList<QPair<QString, QString>> pairEditorThemes = {
        {QStringLiteral("Themes/dayEditorTheme"),   prefs.dayEditorTheme()},
        {QStringLiteral("Themes/nightEditorTheme"), prefs.nightEditorTheme()},
    };
    for (const auto &item : pairEditorThemes) {
        if (Preferences::resolveEditorThemePath(item.second, cfgDir).isEmpty()) {
            res.warnings << QStringLiteral("%1 '%2' not found.").arg(item.first, item.second);
        }
    }
    const QList<QPair<QString, QString>> pairPreviewThemes = {
        {QStringLiteral("Themes/dayPreviewTheme"),   prefs.dayPreviewTheme()},
        {QStringLiteral("Themes/nightPreviewTheme"), prefs.nightPreviewTheme()},
    };
    for (const auto &item : pairPreviewThemes) {
        if (Preferences::resolvePreviewThemePath(item.second, cfgDir).isEmpty()) {
            res.warnings << QStringLiteral("%1 '%2' not found.").arg(item.first, item.second);
        }
    }


    // Check shortcuts
    const QList<QPair<QString, QString>> shortcuts = {
        {QStringLiteral("Shortcuts/toggleEditor"),  prefs.shortcutToggleEditor()},
        {QStringLiteral("Shortcuts/togglePreview"), prefs.shortcutTogglePreview()},
        {QStringLiteral("Shortcuts/copyForAi"),     prefs.shortcutCopyForAi()},
        {QStringLiteral("Shortcuts/paste"),         prefs.shortcutPaste()},
        {QStringLiteral("Shortcuts/showShortcuts"), prefs.shortcutShowShortcuts()},
        {QStringLiteral("Shortcuts/toggleMinimalUi"), prefs.shortcutToggleMinimalUi()},
        {QStringLiteral("Shortcuts/toggleDayNight"),  prefs.shortcutToggleDayNight()},
        {QStringLiteral("Shortcuts/formatTable"),     prefs.shortcutFormatTable()},
    };
    QMap<QString, QString> seen;
    for (const auto &item : shortcuts) {
        if (item.second.trimmed().isEmpty()) {
            res.warnings << QStringLiteral("Shortcut %1 is empty.").arg(item.first);
            continue;
        }
        QKeySequence seq(item.second);
        if (seq.isEmpty()) {
            res.ok = false;
            res.errors << QStringLiteral("Shortcut %1 has invalid key sequence '%2'.")
                              .arg(item.first, item.second);
        } else {
            QString canonical = seq.toString(QKeySequence::PortableText);
            if (seen.contains(canonical)) {
                res.warnings << QStringLiteral("Shortcut conflict: %1 and %2 both use '%3'.")
                                    .arg(seen.value(canonical), item.first, canonical);
            } else {
                seen.insert(canonical, item.first);
            }
        }
    }

    return res;
}

} // namespace Cli
