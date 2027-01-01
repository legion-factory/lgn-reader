#include "PreferencesDialog.h"
#include "Preferences.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFontComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QFrame>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QTabWidget>
#include <QVBoxLayout>

PreferencesDialog::PreferencesDialog(Preferences *prefs, QWidget *parent)
    : QDialog(parent)
    , m_prefs(prefs)
{
    setWindowTitle(tr("Preferences — LgnReader"));
    setMinimumSize(540, 520);

    auto *tabs = new QTabWidget;
    auto *edScroll = new QScrollArea;
    edScroll->setWidgetResizable(true);
    edScroll->setFrameShape(QFrame::NoFrame);
    edScroll->setWidget(createEditorTab());
    tabs->addTab(edScroll,             tr("Editor"));
    tabs->addTab(createMarkdownTab(),  tr("Markdown"));
    tabs->addTab(createPreviewTab(),   tr("Preview"));
    tabs->addTab(createShortcutsTab(), tr("Shortcuts"));

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Apply);

    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        applySettings();
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked,
            this, &PreferencesDialog::applySettings);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(tabs);
    layout->addWidget(buttons);

    loadSettings();
}

// ---------------------------------------------------------------------------
// Editor tab
// ---------------------------------------------------------------------------
QWidget *PreferencesDialog::createEditorTab()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);

    // Font group
    auto *fontGroup = new QGroupBox(tr("Font"));
    auto *fontLayout = new QFormLayout(fontGroup);
    m_fontFamily = new QFontComboBox;
    m_fontFamily->setFontFilters(QFontComboBox::MonospacedFonts);
    m_fontSize = new QSpinBox;
    m_fontSize->setRange(6, 72);
    fontLayout->addRow(tr("Family:"), m_fontFamily);
    fontLayout->addRow(tr("Size:"), m_fontSize);
    layout->addWidget(fontGroup);

    // Theme
    auto *themeGroup = new QGroupBox(tr("Theme"));
    auto *themeLayout = new QFormLayout(themeGroup);
    m_editorTheme = new QComboBox;
    m_editorTheme->addItems(Preferences::availableEditorThemes(m_prefs->configDir()));
    themeLayout->addRow(tr("Editor theme:"), m_editorTheme);

    m_editorPreviewTheme = new QComboBox;
    m_editorPreviewTheme->addItems(Preferences::availablePreviewThemes(m_prefs->configDir()));
    themeLayout->addRow(tr("Preview CSS theme:"), m_editorPreviewTheme);

    m_pairThemes = new QCheckBox(tr("Pair editor and preview themes"));
    m_pairThemes->setChecked(true);
    m_pairThemes->setToolTip(tr("When enabled, choosing an editor theme also selects the matching preview CSS, and the reverse. Uncheck to pick them independently."));
    themeLayout->addRow(m_pairThemes);

    auto *themeNote = new QLabel(tr("The preview pane uses its own CSS theme. Solarized (Dark)+ in the editor pairs with Solarized (Dark) in the preview."));
    themeNote->setWordWrap(true);
    themeLayout->addRow(themeNote);
    layout->addWidget(themeGroup);

    // Day / Night theme pairs
    auto *dnGroup = new QGroupBox(tr("Day / Night Switcher"));
    auto *dnLayout = new QFormLayout(dnGroup);
    const QStringList allEd = Preferences::availableEditorThemes(m_prefs->configDir());
    const QStringList allPv = Preferences::availablePreviewThemes(m_prefs->configDir());
    m_dayEditorTheme = new QComboBox;
    m_dayEditorTheme->addItems(allEd);
    m_dayPreviewTheme = new QComboBox;
    m_dayPreviewTheme->addItems(allPv);
    m_nightEditorTheme = new QComboBox;
    m_nightEditorTheme->addItems(allEd);
    m_nightPreviewTheme = new QComboBox;
    m_nightPreviewTheme->addItems(allPv);
    dnLayout->addRow(tr("Day editor theme:"), m_dayEditorTheme);
    dnLayout->addRow(tr("Day preview CSS:"), m_dayPreviewTheme);
    dnLayout->addRow(tr("Night editor theme:"), m_nightEditorTheme);
    dnLayout->addRow(tr("Night preview CSS:"), m_nightPreviewTheme);
    layout->addWidget(dnGroup);

    connect(m_editorTheme, &QComboBox::currentTextChanged, this, [this](const QString &name) {
        if (m_syncingThemes || !m_pairThemes || !m_pairThemes->isChecked())
            return;
        const QString match = Preferences::matchingPreviewTheme(
            name, Preferences::availablePreviewThemes(m_prefs->configDir()));
        if (match.isEmpty())
            return;
        m_syncingThemes = true;
        m_previewTheme->setCurrentText(match);
        m_editorPreviewTheme->setCurrentText(match);
        m_syncingThemes = false;
    });
    connect(m_editorPreviewTheme, &QComboBox::currentTextChanged, this, [this](const QString &name) {
        if (m_syncingThemes)
            return;
        m_syncingThemes = true;
        m_previewTheme->setCurrentText(name);
        if (m_pairThemes && m_pairThemes->isChecked()) {
            const QString match = Preferences::matchingEditorTheme(
                name, Preferences::availableEditorThemes(m_prefs->configDir()));
            if (!match.isEmpty())
                m_editorTheme->setCurrentText(match);
        }
        m_syncingThemes = false;
    });

    // Layout group
    auto *layoutGroup = new QGroupBox(tr("Layout"));
    auto *layoutForm = new QFormLayout(layoutGroup);
    m_horizontalInset = new QSpinBox;
    m_horizontalInset->setRange(0, 100);
    m_horizontalInset->setSuffix(tr(" px"));
    m_verticalInset = new QSpinBox;
    m_verticalInset->setRange(0, 100);
    m_verticalInset->setSuffix(tr(" px"));
    m_lineSpacing = new QDoubleSpinBox;
    m_lineSpacing->setRange(0.0, 20.0);
    m_lineSpacing->setSingleStep(0.5);
    m_widthLimited = new QCheckBox(tr("Limit editor width"));
    m_maxWidth = new QSpinBox;
    m_maxWidth->setRange(200, 2000);
    m_maxWidth->setSuffix(tr(" px"));
    m_editorOnRight = new QCheckBox(tr("Editor on right side"));

    layoutForm->addRow(tr("Horizontal inset:"), m_horizontalInset);
    layoutForm->addRow(tr("Vertical inset:"), m_verticalInset);
    layoutForm->addRow(tr("Line spacing:"), m_lineSpacing);
    layoutForm->addRow(m_widthLimited);
    layoutForm->addRow(tr("Maximum width:"), m_maxWidth);
    layoutForm->addRow(m_editorOnRight);
    layout->addWidget(layoutGroup);

    // Behavior group
    auto *behaviorGroup = new QGroupBox(tr("Behavior"));
    auto *behaviorLayout = new QVBoxLayout(behaviorGroup);
    m_showWelcome = new QCheckBox(tr("Show Welcome document on startup"));
    m_showWordCount = new QCheckBox(tr("Show word count in status bar"));
    m_syncScrolling = new QCheckBox(tr("Sync editor and preview scrolling"));
    m_autoReload = new QCheckBox(tr("Auto-reload file silently when modified externally"));
    m_vimMode = new QCheckBox(tr("Enable Vim mode (FakeVim)"));
    m_showLineNumbers = new QCheckBox(tr("Show line numbers in the editor gutter"));
    m_completeMatching = new QCheckBox(tr("Auto-complete matching brackets and quotes"));
    m_autoIncrementLists = new QCheckBox(tr("Auto-increment numbered lists"));
    m_convertTabs = new QCheckBox(tr("Convert tabs to spaces"));
    m_ensureNewline = new QCheckBox(tr("Ensure newline at end of file"));
    behaviorLayout->addWidget(m_showWelcome);
    behaviorLayout->addWidget(m_showWordCount);
    behaviorLayout->addWidget(m_syncScrolling);
    behaviorLayout->addWidget(m_autoReload);
    behaviorLayout->addWidget(m_vimMode);
    behaviorLayout->addWidget(m_showLineNumbers);
    behaviorLayout->addWidget(m_completeMatching);
    behaviorLayout->addWidget(m_autoIncrementLists);
    behaviorLayout->addWidget(m_convertTabs);
    behaviorLayout->addWidget(m_ensureNewline);
    layout->addWidget(behaviorGroup);

    layout->addStretch();
    return page;
}

// ---------------------------------------------------------------------------
// Markdown tab
// ---------------------------------------------------------------------------
QWidget *PreferencesDialog::createMarkdownTab()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);

    auto *group = new QGroupBox(tr("Markdown Extensions"));
    auto *groupLayout = new QVBoxLayout(group);

    m_extTables = new QCheckBox(tr("Tables (GFM)"));
    m_extFencedCode = new QCheckBox(tr("Fenced code blocks"));
    m_extAutolink = new QCheckBox(tr("Autolink URLs"));
    m_extStrikethrough = new QCheckBox(tr("Strikethrough (~~text~~)"));
    m_extUnderline = new QCheckBox(tr("Underline (_text_)"));
    m_extSuperscript = new QCheckBox(tr("Superscript (^text^)"));
    m_extHighlight = new QCheckBox(tr("Highlight (==text==)"));
    m_extFootnotes = new QCheckBox(tr("Footnotes ([^1])"));
    m_extMath = new QCheckBox(tr("Math notation ($$...$$)"));
    m_extSmartyPants = new QCheckBox(tr("SmartyPants (smart quotes and dashes)"));

    groupLayout->addWidget(m_extTables);
    groupLayout->addWidget(m_extFencedCode);
    groupLayout->addWidget(m_extAutolink);
    groupLayout->addWidget(m_extStrikethrough);
    groupLayout->addWidget(m_extUnderline);
    groupLayout->addWidget(m_extSuperscript);
    groupLayout->addWidget(m_extHighlight);
    groupLayout->addWidget(m_extFootnotes);
    groupLayout->addWidget(m_extMath);
    groupLayout->addWidget(m_extSmartyPants);

    layout->addWidget(group);
    layout->addStretch();
    return page;
}

// ---------------------------------------------------------------------------
// Preview tab
// ---------------------------------------------------------------------------
QWidget *PreferencesDialog::createPreviewTab()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);

    // Theme
    auto *themeGroup = new QGroupBox(tr("Preview Theme"));
    auto *themeLayout = new QFormLayout(themeGroup);
    m_previewTheme = new QComboBox;
    m_previewTheme->addItems(Preferences::availablePreviewThemes(m_prefs->configDir()));
    themeLayout->addRow(tr("Preview CSS theme:"), m_previewTheme);
    auto *previewNote = new QLabel(tr("This CSS controls the right-hand preview. It is separate from the editor theme unless pairing is enabled on the Editor tab."));
    previewNote->setWordWrap(true);
    themeLayout->addRow(previewNote);
    layout->addWidget(themeGroup);

    connect(m_previewTheme, &QComboBox::currentTextChanged, this, [this](const QString &name) {
        if (m_syncingThemes)
            return;
        m_syncingThemes = true;
        if (m_editorPreviewTheme)
            m_editorPreviewTheme->setCurrentText(name);
        if (m_pairThemes && m_pairThemes->isChecked()) {
            const QString match = Preferences::matchingEditorTheme(
                name, Preferences::availableEditorThemes(m_prefs->configDir()));
            if (!match.isEmpty())
                m_editorTheme->setCurrentText(match);
        }
        m_syncingThemes = false;
    });

    // Rendering options
    auto *renderGroup = new QGroupBox(tr("Rendering"));
    auto *renderLayout = new QVBoxLayout(renderGroup);

    m_taskList = new QCheckBox(tr("Interactive task list checkboxes"));
    m_hardWrap = new QCheckBox(tr("Hard wrap (newlines become <br>)"));
    m_frontMatter = new QCheckBox(tr("Detect Jekyll front-matter"));
    m_renderTOC = new QCheckBox(tr("Render table of contents"));
    renderLayout->addWidget(m_taskList);
    renderLayout->addWidget(m_hardWrap);
    renderLayout->addWidget(m_frontMatter);
    renderLayout->addWidget(m_renderTOC);
    layout->addWidget(renderGroup);

    // Code highlighting
    auto *codeGroup = new QGroupBox(tr("Code Highlighting"));
    auto *codeLayout = new QFormLayout(codeGroup);
    m_syntaxHighlight = new QCheckBox(tr("Enable syntax highlighting in code blocks"));
    m_highlightTheme = new QComboBox;
    m_highlightTheme->addItems({
        "default", "dark", "coy", "funky", "okaidia",
        "solarizedlight", "tomorrow", "twilight"
    });
    m_lineNumbers = new QCheckBox(tr("Show line numbers in code blocks"));
    codeLayout->addRow(m_syntaxHighlight);
    codeLayout->addRow(tr("Prism theme:"), m_highlightTheme);
    codeLayout->addRow(m_lineNumbers);
    layout->addWidget(codeGroup);

    // Diagrams & Math
    auto *diagGroup = new QGroupBox(tr("Math & Diagrams"));
    auto *diagLayout = new QVBoxLayout(diagGroup);
    m_mathJax = new QCheckBox(tr("Enable MathJax rendering"));
    m_mathJaxInline = new QCheckBox(tr("Use single $ for inline math"));
    m_mermaid = new QCheckBox(tr("Render Mermaid diagrams"));
    m_graphviz = new QCheckBox(tr("Render Graphviz diagrams"));
    diagLayout->addWidget(m_mathJax);
    diagLayout->addWidget(m_mathJaxInline);
    diagLayout->addWidget(m_mermaid);
    diagLayout->addWidget(m_graphviz);
    layout->addWidget(diagGroup);

    layout->addStretch();
    return page;
}

// ---------------------------------------------------------------------------
// Shortcuts tab
// ---------------------------------------------------------------------------
QWidget *PreferencesDialog::createShortcutsTab()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);

    auto *group = new QGroupBox(tr("Customizable Shortcuts (Vim-safe defaults)"));
    auto *form = new QFormLayout(group);

    m_keyToggleEditor = new QKeySequenceEdit;
    m_keyTogglePreview = new QKeySequenceEdit;
    m_keyCopyForAi = new QKeySequenceEdit;
    m_keyPaste = new QKeySequenceEdit;
    m_keyShowShortcuts = new QKeySequenceEdit;
    m_keyToggleMinimalUi = new QKeySequenceEdit;
    m_keyToggleDayNight = new QKeySequenceEdit;
    m_keyFormatTable = new QKeySequenceEdit;

    form->addRow(tr("Toggle Editor pane:"), m_keyToggleEditor);
    form->addRow(tr("Toggle Preview pane:"), m_keyTogglePreview);
    form->addRow(tr("Copy Context for AI:"), m_keyCopyForAi);
    form->addRow(tr("Paste from system clipboard:"), m_keyPaste);
    form->addRow(tr("Keyboard Shortcuts sheet:"), m_keyShowShortcuts);
    form->addRow(tr("Toggle Minimal UI:"), m_keyToggleMinimalUi);
    form->addRow(tr("Toggle Day / Night theme:"), m_keyToggleDayNight);
    form->addRow(tr("Format Markdown table:"), m_keyFormatTable);

    auto *resetBtn = new QPushButton(tr("Reset to Defaults"));
    connect(resetBtn, &QPushButton::clicked, this, [this]() {
        m_keyToggleEditor->setKeySequence(QKeySequence(QStringLiteral("Ctrl+Shift+E")));
        m_keyTogglePreview->setKeySequence(QKeySequence(QStringLiteral("Ctrl+Shift+P")));
        m_keyCopyForAi->setKeySequence(QKeySequence(QStringLiteral("Ctrl+Shift+C")));
        m_keyPaste->setKeySequence(QKeySequence(QStringLiteral("Ctrl+Shift+V")));
        m_keyShowShortcuts->setKeySequence(QKeySequence(QStringLiteral("F1")));
        m_keyToggleMinimalUi->setKeySequence(QKeySequence(QStringLiteral("Ctrl+Shift+M")));
        m_keyToggleDayNight->setKeySequence(QKeySequence(QStringLiteral("Ctrl+Shift+T")));
        m_keyFormatTable->setKeySequence(QKeySequence(QStringLiteral("Ctrl+Shift+A")));
    });
    form->addRow(QString(), resetBtn);

    layout->addWidget(group);

    auto *configNote = new QLabel(
        tr("Config file: %1\nCustom themes folder: %2/themes/")
            .arg(m_prefs->settingsFilePath(), m_prefs->configDir()));
    configNote->setWordWrap(true);
    configNote->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(configNote);

    layout->addStretch();
    return page;
}

// ---------------------------------------------------------------------------
// Load / Apply
// ---------------------------------------------------------------------------
void PreferencesDialog::loadSettings()
{
    m_syncingThemes = true;
    // Editor
    QFont font = m_prefs->editorFont();
    m_fontFamily->setCurrentFont(font);
    m_fontSize->setValue(font.pointSize());
    m_editorTheme->setCurrentText(m_prefs->editorStyleName());
    m_horizontalInset->setValue(m_prefs->editorHorizontalInset());
    m_verticalInset->setValue(m_prefs->editorVerticalInset());
    m_lineSpacing->setValue(m_prefs->editorLineSpacing());
    m_widthLimited->setChecked(m_prefs->editorWidthLimited());
    m_maxWidth->setValue(m_prefs->editorMaximumWidth());
    m_editorOnRight->setChecked(m_prefs->editorOnRight());
    if (m_showWelcome) m_showWelcome->setChecked(m_prefs->generalShowWelcome());
    m_showWordCount->setChecked(m_prefs->editorShowWordCount());
    m_syncScrolling->setChecked(m_prefs->editorSyncScrolling());
    m_autoReload->setChecked(m_prefs->editorAutoReload());
    if (m_vimMode) m_vimMode->setChecked(m_prefs->editorVimMode());
    if (m_showLineNumbers) m_showLineNumbers->setChecked(m_prefs->editorShowLineNumbers());
    if (m_dayEditorTheme) m_dayEditorTheme->setCurrentText(m_prefs->dayEditorTheme());
    if (m_dayPreviewTheme) m_dayPreviewTheme->setCurrentText(m_prefs->dayPreviewTheme());
    if (m_nightEditorTheme) m_nightEditorTheme->setCurrentText(m_prefs->nightEditorTheme());
    if (m_nightPreviewTheme) m_nightPreviewTheme->setCurrentText(m_prefs->nightPreviewTheme());
    m_completeMatching->setChecked(m_prefs->editorCompleteMatchingCharacters());
    m_autoIncrementLists->setChecked(m_prefs->editorAutoIncrementNumberedLists());
    m_convertTabs->setChecked(m_prefs->editorConvertTabs());
    m_ensureNewline->setChecked(m_prefs->editorEnsuresNewlineAtEndOfFile());

    // Markdown
    m_extTables->setChecked(m_prefs->extensionTables());
    m_extFencedCode->setChecked(m_prefs->extensionFencedCode());
    m_extAutolink->setChecked(m_prefs->extensionAutolink());
    m_extStrikethrough->setChecked(m_prefs->extensionStrikethrough());
    m_extUnderline->setChecked(m_prefs->extensionUnderline());
    m_extSuperscript->setChecked(m_prefs->extensionSuperscript());
    m_extHighlight->setChecked(m_prefs->extensionHighlight());
    m_extFootnotes->setChecked(m_prefs->extensionFootnotes());
    m_extMath->setChecked(m_prefs->extensionMath());
    m_extSmartyPants->setChecked(m_prefs->extensionSmartyPants());

    // Preview
    m_previewTheme->setCurrentText(m_prefs->htmlStyleName());
    if (m_editorPreviewTheme)
        m_editorPreviewTheme->setCurrentText(m_prefs->htmlStyleName());
    m_taskList->setChecked(m_prefs->htmlTaskList());
    m_hardWrap->setChecked(m_prefs->htmlHardWrap());
    m_mathJax->setChecked(m_prefs->htmlMathJax());
    m_mathJaxInline->setChecked(m_prefs->htmlMathJaxInlineDollar());
    m_syntaxHighlight->setChecked(m_prefs->htmlSyntaxHighlighting());
    m_highlightTheme->setCurrentText(m_prefs->htmlHighlightingThemeName());
    m_lineNumbers->setChecked(m_prefs->htmlLineNumbers());
    m_mermaid->setChecked(m_prefs->htmlMermaid());
    m_graphviz->setChecked(m_prefs->htmlGraphviz());
    m_frontMatter->setChecked(m_prefs->htmlDetectFrontMatter());
    m_renderTOC->setChecked(m_prefs->htmlRendersTOC());

    // Shortcuts
    m_keyToggleEditor->setKeySequence(QKeySequence(m_prefs->shortcutToggleEditor()));
    m_keyTogglePreview->setKeySequence(QKeySequence(m_prefs->shortcutTogglePreview()));
    m_keyCopyForAi->setKeySequence(QKeySequence(m_prefs->shortcutCopyForAi()));
    if (m_keyPaste)
        m_keyPaste->setKeySequence(QKeySequence(m_prefs->shortcutPaste()));
    m_keyShowShortcuts->setKeySequence(QKeySequence(m_prefs->shortcutShowShortcuts()));
    m_keyToggleMinimalUi->setKeySequence(QKeySequence(m_prefs->shortcutToggleMinimalUi()));
    if (m_keyToggleDayNight)
        m_keyToggleDayNight->setKeySequence(QKeySequence(m_prefs->shortcutToggleDayNight()));
    if (m_keyFormatTable)
        m_keyFormatTable->setKeySequence(QKeySequence(m_prefs->shortcutFormatTable()));
    m_syncingThemes = false;
}

void PreferencesDialog::applySettings()
{
    // Editor
    QFont font = m_fontFamily->currentFont();
    font.setPointSize(m_fontSize->value());
    m_prefs->setEditorFont(font);
    m_prefs->setEditorStyleName(m_editorTheme->currentText());
    m_prefs->setEditorHorizontalInset(m_horizontalInset->value());
    m_prefs->setEditorVerticalInset(m_verticalInset->value());
    m_prefs->setEditorLineSpacing(m_lineSpacing->value());
    m_prefs->setEditorWidthLimited(m_widthLimited->isChecked());
    m_prefs->setEditorMaximumWidth(m_maxWidth->value());
    m_prefs->setEditorOnRight(m_editorOnRight->isChecked());
    if (m_showWelcome) m_prefs->setGeneralShowWelcome(m_showWelcome->isChecked());
    m_prefs->setEditorShowWordCount(m_showWordCount->isChecked());
    m_prefs->setEditorSyncScrolling(m_syncScrolling->isChecked());
    m_prefs->setEditorAutoReload(m_autoReload->isChecked());
    if (m_vimMode) m_prefs->setEditorVimMode(m_vimMode->isChecked());
    if (m_showLineNumbers) m_prefs->setEditorShowLineNumbers(m_showLineNumbers->isChecked());
    if (m_dayEditorTheme) m_prefs->setDayEditorTheme(m_dayEditorTheme->currentText());
    if (m_dayPreviewTheme) m_prefs->setDayPreviewTheme(m_dayPreviewTheme->currentText());
    if (m_nightEditorTheme) m_prefs->setNightEditorTheme(m_nightEditorTheme->currentText());
    if (m_nightPreviewTheme) m_prefs->setNightPreviewTheme(m_nightPreviewTheme->currentText());
    m_prefs->setEditorCompleteMatchingCharacters(m_completeMatching->isChecked());
    m_prefs->setEditorAutoIncrementNumberedLists(m_autoIncrementLists->isChecked());
    m_prefs->setEditorConvertTabs(m_convertTabs->isChecked());
    m_prefs->setEditorEnsuresNewlineAtEndOfFile(m_ensureNewline->isChecked());

    // Markdown
    m_prefs->setExtensionTables(m_extTables->isChecked());
    m_prefs->setExtensionFencedCode(m_extFencedCode->isChecked());
    m_prefs->setExtensionAutolink(m_extAutolink->isChecked());
    m_prefs->setExtensionStrikethrough(m_extStrikethrough->isChecked());
    m_prefs->setExtensionUnderline(m_extUnderline->isChecked());
    m_prefs->setExtensionSuperscript(m_extSuperscript->isChecked());
    m_prefs->setExtensionHighlight(m_extHighlight->isChecked());
    m_prefs->setExtensionFootnotes(m_extFootnotes->isChecked());
    m_prefs->setExtensionMath(m_extMath->isChecked());
    m_prefs->setExtensionSmartyPants(m_extSmartyPants->isChecked());

    // Preview
    m_prefs->setHtmlStyleName(m_editorPreviewTheme ? m_editorPreviewTheme->currentText()
                                                   : m_previewTheme->currentText());
    m_prefs->setHtmlTaskList(m_taskList->isChecked());
    m_prefs->setHtmlHardWrap(m_hardWrap->isChecked());
    m_prefs->setHtmlMathJax(m_mathJax->isChecked());
    m_prefs->setHtmlMathJaxInlineDollar(m_mathJaxInline->isChecked());
    m_prefs->setHtmlSyntaxHighlighting(m_syntaxHighlight->isChecked());
    m_prefs->setHtmlHighlightingThemeName(m_highlightTheme->currentText());
    m_prefs->setHtmlLineNumbers(m_lineNumbers->isChecked());
    m_prefs->setHtmlMermaid(m_mermaid->isChecked());
    m_prefs->setHtmlGraphviz(m_graphviz->isChecked());
    m_prefs->setHtmlDetectFrontMatter(m_frontMatter->isChecked());
    m_prefs->setHtmlRendersTOC(m_renderTOC->isChecked());

    // Shortcuts
    m_prefs->setShortcutToggleEditor(
        m_keyToggleEditor->keySequence().toString(QKeySequence::PortableText));
    m_prefs->setShortcutTogglePreview(
        m_keyTogglePreview->keySequence().toString(QKeySequence::PortableText));
    m_prefs->setShortcutCopyForAi(
        m_keyCopyForAi->keySequence().toString(QKeySequence::PortableText));
    if (m_keyPaste)
        m_prefs->setShortcutPaste(
            m_keyPaste->keySequence().toString(QKeySequence::PortableText));
    m_prefs->setShortcutShowShortcuts(
        m_keyShowShortcuts->keySequence().toString(QKeySequence::PortableText));
    m_prefs->setShortcutToggleMinimalUi(
        m_keyToggleMinimalUi->keySequence().toString(QKeySequence::PortableText));
    if (m_keyToggleDayNight)
        m_prefs->setShortcutToggleDayNight(
            m_keyToggleDayNight->keySequence().toString(QKeySequence::PortableText));
    if (m_keyFormatTable)
        m_prefs->setShortcutFormatTable(
            m_keyFormatTable->keySequence().toString(QKeySequence::PortableText));
}
