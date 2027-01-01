#pragma once

#include <QDialog>

class Preferences;

class QCheckBox;
class QLabel;
class QComboBox;
class QFontComboBox;
class QKeySequenceEdit;
class QSpinBox;
class QDoubleSpinBox;
class QTabWidget;

/// Full preferences dialog with tabs for Editor, Markdown, Preview, and Shortcuts.
class PreferencesDialog : public QDialog
{
    Q_OBJECT

public:
    explicit PreferencesDialog(Preferences *prefs, QWidget *parent = nullptr);

private:
    QWidget *createEditorTab();
    QWidget *createMarkdownTab();
    QWidget *createPreviewTab();
    QWidget *createShortcutsTab();
    void loadSettings();
    void applySettings();

    Preferences *m_prefs;

    // Editor tab
    QFontComboBox *m_fontFamily;
    QSpinBox *m_fontSize;
    QComboBox *m_editorTheme;
    QComboBox *m_editorPreviewTheme = nullptr;
    QCheckBox *m_pairThemes = nullptr;
    QComboBox *m_dayEditorTheme = nullptr;
    QComboBox *m_dayPreviewTheme = nullptr;
    QComboBox *m_nightEditorTheme = nullptr;
    QComboBox *m_nightPreviewTheme = nullptr;
    bool m_syncingThemes = false;
    QSpinBox *m_horizontalInset;
    QSpinBox *m_verticalInset;
    QDoubleSpinBox *m_lineSpacing;
    QCheckBox *m_widthLimited;
    QSpinBox *m_maxWidth;
    QCheckBox *m_editorOnRight;
    QCheckBox *m_showWordCount;
    QCheckBox *m_syncScrolling;
    QCheckBox *m_completeMatching;
    QCheckBox *m_autoIncrementLists;
    QCheckBox *m_convertTabs;
    QCheckBox *m_ensureNewline;
    QCheckBox *m_autoReload;
    QCheckBox *m_vimMode = nullptr;
    QCheckBox *m_showLineNumbers = nullptr;
    QCheckBox *m_showWelcome = nullptr;

    // Markdown tab
    QCheckBox *m_extTables;
    QCheckBox *m_extFencedCode;
    QCheckBox *m_extAutolink;
    QCheckBox *m_extStrikethrough;
    QCheckBox *m_extUnderline;
    QCheckBox *m_extSuperscript;
    QCheckBox *m_extHighlight;
    QCheckBox *m_extFootnotes;
    QCheckBox *m_extMath;
    QCheckBox *m_extSmartyPants;

    // Preview tab
    QComboBox *m_previewTheme;
    QCheckBox *m_taskList;
    QCheckBox *m_hardWrap;
    QCheckBox *m_mathJax;
    QCheckBox *m_mathJaxInline;
    QCheckBox *m_syntaxHighlight;
    QComboBox *m_highlightTheme;
    QCheckBox *m_lineNumbers;
    QCheckBox *m_mermaid;
    QCheckBox *m_graphviz;
    QCheckBox *m_frontMatter;
    QCheckBox *m_renderTOC;

    // Shortcuts tab
    QKeySequenceEdit *m_keyToggleEditor;
    QKeySequenceEdit *m_keyTogglePreview;
    QKeySequenceEdit *m_keyCopyForAi;
    QKeySequenceEdit *m_keyPaste = nullptr;
    QKeySequenceEdit *m_keyShowShortcuts;
    QKeySequenceEdit *m_keyToggleMinimalUi;
    QKeySequenceEdit *m_keyToggleDayNight = nullptr;
    QKeySequenceEdit *m_keyFormatTable = nullptr;
};
