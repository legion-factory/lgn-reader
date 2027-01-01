#pragma once

#include <QByteArray>
#include <QFileSystemWatcher>
#include <QFont>
#include <QObject>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QTimer>

class Preferences : public QObject
{
    Q_OBJECT

public:
    explicit Preferences(QObject *parent = nullptr);
    explicit Preferences(const QString &configDir, QObject *parent = nullptr);

    // -- Config & Theme discovery --
    static QString resolveConfigDir();
    static QString defaultSettingsFilePath();
    static bool ensureConfigDirectories(const QString &configDir);
    static QStringList builtInEditorThemes();
    static QStringList builtInPreviewThemes();
    static QStringList availableEditorThemes(const QString &configDir = QString());
    static QStringList availablePreviewThemes(const QString &configDir = QString());
    static QString resolveEditorThemePath(const QString &themeName, const QString &configDir = QString());
    static QString resolvePreviewThemePath(const QString &themeName, const QString &configDir = QString());

    /// Preview CSS that matches an editor theme.
    /// Exact name wins; otherwise a trailing '+' is stripped
    /// (so "Solarized (Dark)+" pairs with "Solarized (Dark)").
    static QString matchingPreviewTheme(const QString &editorTheme,
                                        const QStringList &previewThemes);
    /// Editor theme that matches a preview CSS name.
    /// Exact name wins; otherwise the '+' variant is used if present.
    static QString matchingEditorTheme(const QString &previewTheme,
                                       const QStringList &editorThemes);

    QString configDir() const { return m_configDir; }
    QString settingsFilePath() const { return m_settingsFilePath; }
    void startWatchingConfig();
    void reload();
    void sync();

    // -- General --
    bool generalShowWelcome() const;
    void setGeneralShowWelcome(bool show);

    // -- Editor --
    QString editorStyleName() const;
    void setEditorStyleName(const QString &name);

    QFont editorFont() const;
    void setEditorFont(const QFont &font);

    int editorHorizontalInset() const;
    void setEditorHorizontalInset(int px);

    int editorVerticalInset() const;
    void setEditorVerticalInset(int px);

    qreal editorLineSpacing() const;
    void setEditorLineSpacing(qreal spacing);

    bool editorWidthLimited() const;
    void setEditorWidthLimited(bool limited);

    int editorMaximumWidth() const;
    void setEditorMaximumWidth(int px);

    bool editorOnRight() const;
    void setEditorOnRight(bool right);

    bool editorShowWordCount() const;
    void setEditorShowWordCount(bool show);

    bool editorSyncScrolling() const;
    void setEditorSyncScrolling(bool sync);

    bool editorCompleteMatchingCharacters() const;
    void setEditorCompleteMatchingCharacters(bool complete);

    bool editorAutoIncrementNumberedLists() const;
    void setEditorAutoIncrementNumberedLists(bool increment);

    bool editorConvertTabs() const;
    void setEditorConvertTabs(bool convert);

    bool editorEnsuresNewlineAtEndOfFile() const;
    void setEditorEnsuresNewlineAtEndOfFile(bool ensure);

    bool editorAutoReload() const;
    void setEditorAutoReload(bool autoReload);

    bool editorVimMode() const;
    void setEditorVimMode(bool enabled);

    bool editorShowLineNumbers() const;
    void setEditorShowLineNumbers(bool show);

    // -- Markdown extensions --
    bool extensionTables() const;
    void setExtensionTables(bool on);

    bool extensionFencedCode() const;
    void setExtensionFencedCode(bool on);

    bool extensionAutolink() const;
    void setExtensionAutolink(bool on);

    bool extensionStrikethrough() const;
    void setExtensionStrikethrough(bool on);

    bool extensionUnderline() const;
    void setExtensionUnderline(bool on);

    bool extensionSuperscript() const;
    void setExtensionSuperscript(bool on);

    bool extensionHighlight() const;
    void setExtensionHighlight(bool on);

    bool extensionFootnotes() const;
    void setExtensionFootnotes(bool on);

    bool extensionMath() const;
    void setExtensionMath(bool on);

    bool extensionSmartyPants() const;
    void setExtensionSmartyPants(bool on);

    // -- HTML / Preview rendering --
    QString htmlStyleName() const;
    void setHtmlStyleName(const QString &name);

    bool htmlTaskList() const;
    void setHtmlTaskList(bool on);

    bool htmlHardWrap() const;
    void setHtmlHardWrap(bool on);

    bool htmlMathJax() const;
    void setHtmlMathJax(bool on);

    bool htmlMathJaxInlineDollar() const;
    void setHtmlMathJaxInlineDollar(bool on);

    bool htmlSyntaxHighlighting() const;
    void setHtmlSyntaxHighlighting(bool on);

    QString htmlHighlightingThemeName() const;
    void setHtmlHighlightingThemeName(const QString &name);

    bool htmlLineNumbers() const;
    void setHtmlLineNumbers(bool on);

    bool htmlMermaid() const;
    void setHtmlMermaid(bool on);

    bool htmlGraphviz() const;
    void setHtmlGraphviz(bool on);

    bool htmlDetectFrontMatter() const;
    void setHtmlDetectFrontMatter(bool on);

    bool htmlRendersTOC() const;
    void setHtmlRendersTOC(bool on);

    // -- Window & Pane visibility --
    bool windowEditorVisible() const;
    void setWindowEditorVisible(bool visible);

    bool windowPreviewVisible() const;
    void setWindowPreviewVisible(bool visible);

    QByteArray windowGeometry() const;
    void setWindowGeometry(const QByteArray &data);

    QByteArray windowState() const;
    void setWindowState(const QByteArray &data);

    QByteArray windowSplitterState() const;
    void setWindowSplitterState(const QByteArray &data);

    bool windowMinimalUi() const;
    void setWindowMinimalUi(bool minimal);

    // -- Day / Night theme pairs --
    QString dayEditorTheme() const;
    void setDayEditorTheme(const QString &name);

    QString dayPreviewTheme() const;
    void setDayPreviewTheme(const QString &name);

    QString nightEditorTheme() const;
    void setNightEditorTheme(const QString &name);

    QString nightPreviewTheme() const;
    void setNightPreviewTheme(const QString &name);

    bool isNightThemeActive() const;
    void applyDayTheme();
    void applyNightTheme();
    /// Toggle between configured Day and Night theme pairs. Returns true if switched to Night.
    bool toggleDayNightTheme();

    // -- Easter Egg --
    /// "auto" (~45% chance), "always", or "never"

    // -- Shortcuts (Vim-safe defaults) --
    QString shortcutToggleEditor() const;
    void setShortcutToggleEditor(const QString &seq);

    QString shortcutTogglePreview() const;
    void setShortcutTogglePreview(const QString &seq);

    QString shortcutCopyForAi() const;
    void setShortcutCopyForAi(const QString &seq);

    QString shortcutPaste() const;
    void setShortcutPaste(const QString &seq);

    QString shortcutShowShortcuts() const;
    void setShortcutShowShortcuts(const QString &seq);

    QString shortcutToggleMinimalUi() const;
    void setShortcutToggleMinimalUi(const QString &seq);

    QString shortcutToggleDayNight() const;
    void setShortcutToggleDayNight(const QString &seq);

    QString shortcutFormatTable() const;
    void setShortcutFormatTable(const QString &seq);

    void resetShortcutsToDefaults();

signals:
    void changed();
    void externalConfigChanged();

private:
    void setupWatcherPaths();
    void markSelfWrite();

    QString m_configDir;
    QString m_settingsFilePath;
    QSettings m_settings;
    QFileSystemWatcher *m_configWatcher = nullptr;
    QTimer *m_reloadDebounce = nullptr;
    bool m_selfWritePending = false;
};
