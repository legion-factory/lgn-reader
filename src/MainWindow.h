#pragma once

#include "CliOptions.h"

#include <QMainWindow>
#include <QTimer>

class Document;
class EasterEggWidget;
class Editor;
class FindReplaceDialog;
class PreviewWidget;
class Preferences;

class QAction;
class QLabel;
class QSplitter;
class QStackedWidget;
class QToolBar;
class QToolButton;

/// Main application window with split-pane editor, preview, and cyberpunk easter egg.
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    void openFile(const QString &path);
    void applyLaunchMode(LaunchMode mode);
    void goToLine(int line);
    void setMinimalUi(bool minimal);
    void applyLaunchMinimal(bool minimal);
    void applyLaunchTheme(LaunchTheme theme);

    /// Status bar stays visible in Minimal/Zen mode when Vim is active so the
    /// command line (`:`, `/`, pending keys, mode) remains reachable.
    static bool statusBarShouldBeVisible(bool minimalUi, bool vimEnabled, bool showWordCount);
    static QString welcomeDocumentText();

protected:
    void closeEvent(QCloseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    // Setup
    void createActions();
    void createMenus();
    void createToolBar();
    void createStatusBar();
    void applyShortcuts();
    void applyMinimalUi();
    void applyChromeTheme();
    void updateVimModeIndicator();
    void updateStatusBarVisibility();
    void registerWindowShortcut(QAction *action);
    void updatePaneVisibility();
    void restoreWindowState();
    void saveWindowState();

    // Slots
    void onNew();
    void onOpen();
    void onSave();
    void onSaveAs();
    void onExportHtml();
    void onExportPdf();
    void onFindReplace();
    void onCopyForAi();
    void onShowShortcuts();
    void onOpenConfigFolder();
    void onTextChanged();
    void onHtmlReady(const QString &html);
    void onPreferencesDialog();
    void onToggleEditor();
    void onTogglePreview();
    void onToggleMinimalUi();
    void onToggleDayNight();
    void onToggleVimMode(bool enabled);
    void onFormatTable();
    void onFormatAllTables();
    void applyEditorSide();
    void applyPreviewChrome();
    void onEditorScrollChanged();
    void onPreviewScrollChanged(qreal fraction);
    void onCheckboxToggled(int index);
    void onPreviewTextDoubleClicked(const QString &text);
    void onFileChangedExternally();
    void performExternalReload();
    void onWordCountChanged(int words, int chars);
    void updateTitle();
    bool maybeSave();

    // Components
    Preferences *m_prefs;
    Document *m_document;
    Editor *m_editor;
    PreviewWidget *m_preview;
    QSplitter *m_splitter;
    EasterEggWidget *m_easterEgg;
    QStackedWidget *m_centralStack;
    QLabel *m_wordCountLabel;
    QLabel *m_vimModeLabel = nullptr;
    QLabel *m_vimStatusDataLabel = nullptr;
    QLabel *m_minimalHint = nullptr;
    QToolBar *m_toolbar = nullptr;
    QToolButton *m_vimBtn = nullptr;
    QToolButton *m_themeBtn = nullptr;
    QToolButton *m_layoutBtn = nullptr;
    FindReplaceDialog *m_findReplace = nullptr;

    // Actions with customizable shortcuts
    QAction *m_actToggleEditor = nullptr;
    QAction *m_actTogglePreview = nullptr;
    QAction *m_actCopyForAi = nullptr;
    QAction *m_actPaste = nullptr;
    QAction *m_actShowShortcuts = nullptr;
    QAction *m_actToggleMinimalUi = nullptr;
    QAction *m_actToggleDayNight = nullptr;
    QAction *m_actToggleVimMode = nullptr;
    QAction *m_actFormatTable = nullptr;
    QAction *m_actFormatAllTables = nullptr;
    QAction *m_actNew = nullptr;
    QAction *m_actOpen = nullptr;
    QAction *m_actSave = nullptr;
    QAction *m_actSaveAs = nullptr;
    QAction *m_actFind = nullptr;
    QAction *m_actQuit = nullptr;
    QAction *m_actPrefs = nullptr;
    QAction *m_layoutToggleEditorAct = nullptr;
    QAction *m_layoutTogglePreviewAct = nullptr;

    // State
    bool m_editorOnRight = false;
    bool m_editorVisible = true;
    bool m_previewVisible = true;
    bool m_modeOverridden = false;
    bool m_minimalUi = false;
    bool m_minimalOverridden = false;
    bool m_syncingScroll = false;
    bool m_forceClose = false;
    qreal m_lastPreviewScroll = 0.0;
    QTimer *m_scrollSyncTimer = nullptr;
    QTimer *m_externalReloadTimer = nullptr;
};
