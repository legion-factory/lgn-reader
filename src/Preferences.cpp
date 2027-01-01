#include "Preferences.h"
#include "ThemeParser.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

// ---------------------------------------------------------------------------
// Static config & theme discovery
// ---------------------------------------------------------------------------
QString Preferences::resolveConfigDir()
{
    QString envDir = qEnvironmentVariable("LGNREADER_CONFIG_DIR").trimmed();
    if (!envDir.isEmpty())
        return QDir::cleanPath(envDir);

    QString appDir = QCoreApplication::applicationDirPath();
    if (!appDir.isEmpty()) {
        QDir base(appDir);
        if (QFileInfo::exists(base.filePath(QStringLiteral("portable.flag"))) ||
            QFileInfo::exists(base.filePath(QStringLiteral("config/settings.ini"))) ||
            QDir(base.filePath(QStringLiteral("config"))).exists()) {
            return QDir::cleanPath(base.filePath(QStringLiteral("config")));
        }
    }

    QString stdDir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if (!stdDir.isEmpty())
        return QDir::cleanPath(stdDir);

    return QDir::cleanPath(QDir::home().filePath(QStringLiteral(".lgnreader")));
}

QString Preferences::defaultSettingsFilePath()
{
    return QDir(resolveConfigDir()).filePath(QStringLiteral("settings.ini"));
}

bool Preferences::ensureConfigDirectories(const QString &configDir)
{
    if (configDir.isEmpty())
        return false;
    QDir root(configDir);
    bool ok = root.mkpath(QStringLiteral("."));
    ok = root.mkpath(QStringLiteral("themes/editor")) && ok;
    ok = root.mkpath(QStringLiteral("themes/preview")) && ok;
    return ok;
}

QStringList Preferences::builtInEditorThemes()
{
    return {
        QStringLiteral("Mou Fresh Air"),
        QStringLiteral("Mou Fresh Air+"),
        QStringLiteral("Mou Night"),
        QStringLiteral("Mou Night+"),
        QStringLiteral("Mou Paper"),
        QStringLiteral("Mou Paper+"),
        QStringLiteral("Solarized (Dark)"),
        QStringLiteral("Solarized (Dark)+"),
        QStringLiteral("Solarized (Light)"),
        QStringLiteral("Solarized (Light)+"),
        QStringLiteral("Tomorrow"),
        QStringLiteral("Tomorrow+"),
        QStringLiteral("Tomorrow Blue"),
        QStringLiteral("Writer"),
        QStringLiteral("Writer+")
    };
}

QStringList Preferences::builtInPreviewThemes()
{
    return {
        QStringLiteral("GitHub"),
        QStringLiteral("GitHub2"),
        QStringLiteral("GitHub-2020"),
        QStringLiteral("GitHub Tomorrow"),
        QStringLiteral("Clearness"),
        QStringLiteral("Clearness Dark"),
        QStringLiteral("Solarized (Light)"),
        QStringLiteral("Solarized (Dark)")
    };
}

QStringList Preferences::availableEditorThemes(const QString &configDir)
{
    QStringList names = builtInEditorThemes();
    QString dirPath = configDir.isEmpty() ? resolveConfigDir() : configDir;
    QDir customDir(QDir(dirPath).filePath(QStringLiteral("themes/editor")));
    if (customDir.exists()) {
        const QFileInfoList entries = customDir.entryInfoList(
            {QStringLiteral("*.style")}, QDir::Files, QDir::Name | QDir::IgnoreCase);
        for (const QFileInfo &fi : entries) {
            QString base = fi.completeBaseName();
            if (!base.isEmpty() && !names.contains(base))
                names.append(base);
        }
    }
    return names;
}

QStringList Preferences::availablePreviewThemes(const QString &configDir)
{
    QStringList names = builtInPreviewThemes();
    QString dirPath = configDir.isEmpty() ? resolveConfigDir() : configDir;
    QDir customDir(QDir(dirPath).filePath(QStringLiteral("themes/preview")));
    if (customDir.exists()) {
        const QFileInfoList entries = customDir.entryInfoList(
            {QStringLiteral("*.css")}, QDir::Files, QDir::Name | QDir::IgnoreCase);
        for (const QFileInfo &fi : entries) {
            QString base = fi.completeBaseName();
            if (!base.isEmpty() && !names.contains(base))
                names.append(base);
        }
    }
    return names;
}

QString Preferences::resolveEditorThemePath(const QString &themeName, const QString &configDir)
{
    if (themeName.isEmpty())
        return QString();
    QString dirPath = configDir.isEmpty() ? resolveConfigDir() : configDir;
    QString customPath = QDir(dirPath).filePath(QStringLiteral("themes/editor/%1.style").arg(themeName));
    if (QFileInfo::exists(customPath))
        return customPath;
    QString builtinPath = QStringLiteral(":/themes/%1.style").arg(themeName);
    if (QFile::exists(builtinPath))
        return builtinPath;
    return QString();
}

QString Preferences::resolvePreviewThemePath(const QString &themeName, const QString &configDir)
{
    if (themeName.isEmpty())
        return QString();
    QString dirPath = configDir.isEmpty() ? resolveConfigDir() : configDir;
    QString customPath = QDir(dirPath).filePath(QStringLiteral("themes/preview/%1.css").arg(themeName));
    if (QFileInfo::exists(customPath))
        return customPath;
    QString builtinPath = QStringLiteral(":/styles/%1.css").arg(themeName);
    if (QFile::exists(builtinPath))
        return builtinPath;
    return QString();
}

// ---------------------------------------------------------------------------
// Constructors & hot-reload watcher
// ---------------------------------------------------------------------------
Preferences::Preferences(QObject *parent)
    : Preferences(resolveConfigDir(), parent)
{
}

Preferences::Preferences(const QString &configDir, QObject *parent)
    : QObject(parent)
    , m_configDir(configDir.isEmpty() ? resolveConfigDir() : QDir::cleanPath(configDir))
    , m_settingsFilePath(QDir(m_configDir).filePath(QStringLiteral("settings.ini")))
    , m_settings(m_settingsFilePath, QSettings::IniFormat)
{
    QDir().mkpath(m_configDir);
}

void Preferences::startWatchingConfig()
{
    ensureConfigDirectories(m_configDir);

    if (!m_configWatcher) {
        m_configWatcher = new QFileSystemWatcher(this);
        m_reloadDebounce = new QTimer(this);
        m_reloadDebounce->setSingleShot(true);
        m_reloadDebounce->setInterval(350);

        auto triggerDebounce = [this]() {
            setupWatcherPaths();
            if (m_selfWritePending) {
                m_selfWritePending = false;
                return;
            }
            m_reloadDebounce->start();
        };

        connect(m_configWatcher, &QFileSystemWatcher::fileChanged, this, triggerDebounce);
        connect(m_configWatcher, &QFileSystemWatcher::directoryChanged, this, triggerDebounce);
        connect(m_reloadDebounce, &QTimer::timeout, this, [this]() {
            m_settings.sync();
            emit externalConfigChanged();
            emit changed();
        });
    }

    setupWatcherPaths();
}

void Preferences::setupWatcherPaths()
{
    if (!m_configWatcher)
        return;

    const QStringList dirs = {
        m_configDir,
        QDir(m_configDir).filePath(QStringLiteral("themes/editor")),
        QDir(m_configDir).filePath(QStringLiteral("themes/preview"))
    };
    for (const QString &d : dirs) {
        if (QDir(d).exists() && !m_configWatcher->directories().contains(d))
            m_configWatcher->addPath(d);
    }
    if (QFileInfo::exists(m_settingsFilePath) &&
        !m_configWatcher->files().contains(m_settingsFilePath)) {
        m_configWatcher->addPath(m_settingsFilePath);
    }
}

void Preferences::markSelfWrite()
{
    if (m_configWatcher)
        m_selfWritePending = true;
}

void Preferences::reload()
{
    m_settings.sync();
    emit changed();
}

void Preferences::sync()
{
    markSelfWrite();
    m_settings.sync();
}

// ---------------------------------------------------------------------------
// Helper macros for boilerplate getters/setters
// ---------------------------------------------------------------------------
#define PREF_STRING(key, getter, setter, defaultVal)     QString Preferences::getter() const { return m_settings.value(key, defaultVal).toString(); }     void Preferences::setter(const QString &v) { markSelfWrite(); m_settings.setValue(key, v); m_settings.sync(); emit changed(); }

#define PREF_BOOL(key, getter, setter, defaultVal)     bool Preferences::getter() const { return m_settings.value(key, defaultVal).toBool(); }     void Preferences::setter(bool v) { markSelfWrite(); m_settings.setValue(key, v); m_settings.sync(); emit changed(); }

#define PREF_INT(key, getter, setter, defaultVal)     int Preferences::getter() const { return m_settings.value(key, defaultVal).toInt(); }     void Preferences::setter(int v) { markSelfWrite(); m_settings.setValue(key, v); m_settings.sync(); emit changed(); }

#define PREF_REAL(key, getter, setter, defaultVal)     qreal Preferences::getter() const { return m_settings.value(key, defaultVal).toReal(); }     void Preferences::setter(qreal v) { markSelfWrite(); m_settings.setValue(key, v); m_settings.sync(); emit changed(); }

// -- General ---------------------------------------------------------------
bool Preferences::generalShowWelcome() const
{
    if (m_settings.contains(QStringLiteral("general/showWelcome")))
        return m_settings.value(QStringLiteral("general/showWelcome"), true).toBool();
    if (m_settings.contains(QStringLiteral("showWelcome")))
        return m_settings.value(QStringLiteral("showWelcome"), true).toBool();
    return true;
}

void Preferences::setGeneralShowWelcome(bool show)
{
    markSelfWrite();
    m_settings.setValue(QStringLiteral("general/showWelcome"), show);
    if (m_settings.contains(QStringLiteral("showWelcome")))
        m_settings.remove(QStringLiteral("showWelcome"));
    m_settings.sync();
    emit changed();
}

// -- Editor ----------------------------------------------------------------
PREF_STRING("editor/styleName",   editorStyleName,   setEditorStyleName,   "Tomorrow+")

QFont Preferences::editorFont() const
{
#ifdef Q_OS_WIN
    QFont def("Consolas", 14);
#elif defined(Q_OS_MACOS)
    QFont def("Menlo", 14);
#else
    QFont def("Monospace", 14);
#endif
    def.setStyleHint(QFont::Monospace);
    QString family = m_settings.value("editor/fontFamily", def.family()).toString();
    int size = m_settings.value("editor/fontSize", def.pointSize()).toInt();
    QFont f(family, size);
    f.setStyleHint(QFont::Monospace);
    return f;
}

void Preferences::setEditorFont(const QFont &font)
{
    markSelfWrite();
    m_settings.setValue("editor/fontFamily", font.family());
    m_settings.setValue("editor/fontSize", font.pointSize());
    m_settings.sync();
    emit changed();
}

PREF_INT ("editor/horizontalInset",  editorHorizontalInset,  setEditorHorizontalInset,  15)
PREF_INT ("editor/verticalInset",    editorVerticalInset,    setEditorVerticalInset,    30)
PREF_REAL("editor/lineSpacing",      editorLineSpacing,      setEditorLineSpacing,      3.0)
PREF_BOOL("editor/widthLimited",     editorWidthLimited,     setEditorWidthLimited,     false)
PREF_INT ("editor/maximumWidth",     editorMaximumWidth,     setEditorMaximumWidth,     800)
PREF_BOOL("editor/onRight",          editorOnRight,          setEditorOnRight,          false)
PREF_BOOL("editor/showWordCount",    editorShowWordCount,    setEditorShowWordCount,    true)
PREF_BOOL("editor/syncScrolling",    editorSyncScrolling,    setEditorSyncScrolling,    true)
PREF_BOOL("editor/completeMatching", editorCompleteMatchingCharacters, setEditorCompleteMatchingCharacters, true)
PREF_BOOL("editor/autoIncrementLists", editorAutoIncrementNumberedLists, setEditorAutoIncrementNumberedLists, true)
PREF_BOOL("editor/convertTabs",      editorConvertTabs,      setEditorConvertTabs,      true)
PREF_BOOL("editor/ensureNewline",    editorEnsuresNewlineAtEndOfFile, setEditorEnsuresNewlineAtEndOfFile, true)
PREF_BOOL("editor/autoReload",       editorAutoReload,       setEditorAutoReload,       true)
PREF_BOOL("editor/vimMode",          editorVimMode,          setEditorVimMode,          false)
PREF_BOOL("editor/showLineNumbers",  editorShowLineNumbers,  setEditorShowLineNumbers,  true)

// -- Markdown extensions ---------------------------------------------------
PREF_BOOL("markdown/tables",         extensionTables,         setExtensionTables,         true)
PREF_BOOL("markdown/fencedCode",     extensionFencedCode,     setExtensionFencedCode,     true)
PREF_BOOL("markdown/autolink",       extensionAutolink,       setExtensionAutolink,       true)
PREF_BOOL("markdown/strikethrough",  extensionStrikethrough,  setExtensionStrikethrough,  true)
PREF_BOOL("markdown/underline",      extensionUnderline,      setExtensionUnderline,      false)
PREF_BOOL("markdown/superscript",    extensionSuperscript,    setExtensionSuperscript,    false)
PREF_BOOL("markdown/highlight",      extensionHighlight,      setExtensionHighlight,      false)
PREF_BOOL("markdown/footnotes",      extensionFootnotes,      setExtensionFootnotes,      false)
PREF_BOOL("markdown/math",           extensionMath,           setExtensionMath,           true)
PREF_BOOL("markdown/smartyPants",    extensionSmartyPants,    setExtensionSmartyPants,    false)

// -- HTML / Preview --------------------------------------------------------
PREF_STRING("html/styleName",        htmlStyleName,           setHtmlStyleName,           "GitHub2")
PREF_BOOL  ("html/taskList",         htmlTaskList,            setHtmlTaskList,            true)
PREF_BOOL  ("html/hardWrap",         htmlHardWrap,            setHtmlHardWrap,            false)
PREF_BOOL  ("html/mathJax",          htmlMathJax,             setHtmlMathJax,             true)
PREF_BOOL  ("html/mathJaxInline",    htmlMathJaxInlineDollar, setHtmlMathJaxInlineDollar, false)
PREF_BOOL  ("html/syntaxHighlight",  htmlSyntaxHighlighting,  setHtmlSyntaxHighlighting,  true)
PREF_STRING("html/highlightTheme",   htmlHighlightingThemeName, setHtmlHighlightingThemeName, "default")
PREF_BOOL  ("html/lineNumbers",      htmlLineNumbers,         setHtmlLineNumbers,         false)
PREF_BOOL  ("html/mermaid",          htmlMermaid,             setHtmlMermaid,             false)
PREF_BOOL  ("html/graphviz",         htmlGraphviz,            setHtmlGraphviz,            false)
PREF_BOOL  ("html/frontMatter",      htmlDetectFrontMatter,   setHtmlDetectFrontMatter,   false)
PREF_BOOL  ("html/renderTOC",        htmlRendersTOC,          setHtmlRendersTOC,          false)

// -- Window & Pane visibility ----------------------------------------------
bool Preferences::windowEditorVisible() const
{
    return m_settings.value("window/editorVisible", true).toBool();
}

void Preferences::setWindowEditorVisible(bool visible)
{
    markSelfWrite();
    m_settings.setValue("window/editorVisible", visible);
    m_settings.sync();
}

bool Preferences::windowPreviewVisible() const
{
    return m_settings.value("window/previewVisible", true).toBool();
}

void Preferences::setWindowPreviewVisible(bool visible)
{
    markSelfWrite();
    m_settings.setValue("window/previewVisible", visible);
    m_settings.sync();
}

QByteArray Preferences::windowGeometry() const
{
    return m_settings.value("window/geometry").toByteArray();
}

void Preferences::setWindowGeometry(const QByteArray &data)
{
    markSelfWrite();
    m_settings.setValue("window/geometry", data);
}

QByteArray Preferences::windowState() const
{
    return m_settings.value("window/state").toByteArray();
}

void Preferences::setWindowState(const QByteArray &data)
{
    markSelfWrite();
    m_settings.setValue("window/state", data);
}

bool Preferences::windowMinimalUi() const
{
    return m_settings.value("window/minimalUi", false).toBool();
}

void Preferences::setWindowMinimalUi(bool minimal)
{
    markSelfWrite();
    m_settings.setValue("window/minimalUi", minimal);
    m_settings.sync();
}

QByteArray Preferences::windowSplitterState() const
{
    return m_settings.value("window/splitter").toByteArray();
}

void Preferences::setWindowSplitterState(const QByteArray &data)
{
    markSelfWrite();
    m_settings.setValue("window/splitter", data);
}

// -- Shortcuts (Vim-safe defaults) -----------------------------------------
QString Preferences::shortcutToggleEditor() const
{
    QString v = m_settings.value("Shortcuts/toggleEditor", QStringLiteral("Ctrl+Shift+E")).toString();
    // Alt+E is the Windows &Edit menu mnemonic, so the old default never reached the pane toggle.
    if (v.compare(QStringLiteral("Alt+E"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("Ctrl+Shift+E");
    return v;
}

void Preferences::setShortcutToggleEditor(const QString &v)
{
    markSelfWrite();
    m_settings.setValue("Shortcuts/toggleEditor", v);
    m_settings.sync();
    emit changed();
}

QString Preferences::shortcutTogglePreview() const
{
    QString v = m_settings.value("Shortcuts/togglePreview", QStringLiteral("Ctrl+Shift+P")).toString();
    if (v.compare(QStringLiteral("Alt+P"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("Ctrl+Shift+P");
    return v;
}

void Preferences::setShortcutTogglePreview(const QString &v)
{
    markSelfWrite();
    m_settings.setValue("Shortcuts/togglePreview", v);
    m_settings.sync();
    emit changed();
}

PREF_STRING("Shortcuts/copyForAi",     shortcutCopyForAi,     setShortcutCopyForAi,     "Ctrl+Shift+C")
PREF_STRING("Shortcuts/paste",         shortcutPaste,         setShortcutPaste,         "Ctrl+Shift+V")
PREF_STRING("Shortcuts/showShortcuts", shortcutShowShortcuts, setShortcutShowShortcuts, "F1")
// -- Day / Night theme pairs -----------------------------------------------
PREF_STRING("Themes/dayEditorTheme",    dayEditorTheme,    setDayEditorTheme,    "Solarized (Light)+")
PREF_STRING("Themes/dayPreviewTheme",   dayPreviewTheme,   setDayPreviewTheme,   "Solarized (Light)")
PREF_STRING("Themes/nightEditorTheme",  nightEditorTheme,  setNightEditorTheme,  "Solarized (Dark)+")
PREF_STRING("Themes/nightPreviewTheme", nightPreviewTheme, setNightPreviewTheme, "Solarized (Dark)")

bool Preferences::isNightThemeActive() const
{
    const QString current = editorStyleName();
    if (current.compare(nightEditorTheme(), Qt::CaseInsensitive) == 0)
        return true;
    if (current.compare(dayEditorTheme(), Qt::CaseInsensitive) == 0)
        return false;
    const QString path = resolveEditorThemePath(current, m_configDir);
    if (!path.isEmpty()) {
        EditorTheme t = EditorTheme::load(path);
        return t.background.lightnessF() < 0.5;
    }
    return current.contains(QStringLiteral("Dark"), Qt::CaseInsensitive) ||
           current.contains(QStringLiteral("Night"), Qt::CaseInsensitive);
}

void Preferences::applyDayTheme()
{
    markSelfWrite();
    m_settings.setValue("editor/styleName", dayEditorTheme());
    m_settings.setValue("html/styleName", dayPreviewTheme());
    m_settings.sync();
    emit changed();
}

void Preferences::applyNightTheme()
{
    markSelfWrite();
    m_settings.setValue("editor/styleName", nightEditorTheme());
    m_settings.setValue("html/styleName", nightPreviewTheme());
    m_settings.sync();
    emit changed();
}

bool Preferences::toggleDayNightTheme()
{
    if (isNightThemeActive()) {
        applyDayTheme();
        return false;
    }
    applyNightTheme();
    return true;
}

// -- Easter Egg ------------------------------------------------------------

PREF_STRING("Shortcuts/toggleMinimalUi", shortcutToggleMinimalUi, setShortcutToggleMinimalUi, "Ctrl+Shift+M")
PREF_STRING("Shortcuts/toggleDayNight",  shortcutToggleDayNight,  setShortcutToggleDayNight,  "Ctrl+Shift+T")
PREF_STRING("Shortcuts/formatTable",     shortcutFormatTable,     setShortcutFormatTable,     "Ctrl+Shift+A")

void Preferences::resetShortcutsToDefaults()
{
    markSelfWrite();
    m_settings.setValue("Shortcuts/toggleEditor",  QStringLiteral("Ctrl+Shift+E"));
    m_settings.setValue("Shortcuts/togglePreview", QStringLiteral("Ctrl+Shift+P"));
    m_settings.setValue("Shortcuts/copyForAi",     QStringLiteral("Ctrl+Shift+C"));
    m_settings.setValue("Shortcuts/paste",         QStringLiteral("Ctrl+Shift+V"));
    m_settings.setValue("Shortcuts/showShortcuts", QStringLiteral("F1"));
    m_settings.setValue("Shortcuts/toggleMinimalUi", QStringLiteral("Ctrl+Shift+M"));
    m_settings.setValue("Shortcuts/toggleDayNight",  QStringLiteral("Ctrl+Shift+T"));
    m_settings.setValue("Shortcuts/formatTable",     QStringLiteral("Ctrl+Shift+A"));
    m_settings.sync();
    emit changed();
}

#undef PREF_STRING
#undef PREF_BOOL
#undef PREF_INT
#undef PREF_REAL

QString Preferences::matchingPreviewTheme(const QString &editorTheme,
                                          const QStringList &previewThemes)
{
    if (editorTheme.isEmpty())
        return QString();
    if (previewThemes.contains(editorTheme))
        return editorTheme;
    QString base = editorTheme;
    while (base.endsWith(QLatin1Char('+')))
        base.chop(1);
    base = base.trimmed();
    if (!base.isEmpty() && previewThemes.contains(base))
        return base;
    return QString();
}

QString Preferences::matchingEditorTheme(const QString &previewTheme,
                                         const QStringList &editorThemes)
{
    if (previewTheme.isEmpty())
        return QString();
    if (editorThemes.contains(previewTheme))
        return previewTheme;
    const QString plus = previewTheme + QLatin1Char('+');
    if (editorThemes.contains(plus))
        return plus;
    return QString();
}
