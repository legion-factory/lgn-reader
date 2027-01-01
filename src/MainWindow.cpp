#include "MainWindow.h"
#include "AiContext.h"
#include "Document.h"
#include "EasterEggWidget.h"
#include "Editor.h"
#include "FindReplaceDialog.h"
#include "MarkdownRenderer.h"
#include "Preferences.h"
#include "PreferencesDialog.h"
#include "PreviewWidget.h"
#include "ShortcutsDialog.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QKeySequence>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPainterPath>
#include <cmath>
#include <QRegularExpression>
#include <QScrollBar>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QTextBlock>
#include <QTextStream>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QToolBar>


namespace {

QColor blendChromeColor(const QColor &a, const QColor &b, qreal ratioA)
{
    const qreal rb = 1.0 - ratioA;
    return QColor::fromRgbF(
        a.redF() * ratioA + b.redF() * rb,
        a.greenF() * ratioA + b.greenF() * rb,
        a.blueF() * ratioA + b.blueF() * rb);
}

QIcon tintedToolbarIcon(const QString &name, const QColor &color)
{
    QPixmap src(QStringLiteral(":/icons/toolbar/%1.png").arg(name));
    if (src.isNull())
        return QIcon();
    QImage img = src.toImage().convertToFormat(QImage::Format_ARGB32);
    const int r = color.red();
    const int g = color.green();
    const int b = color.blue();
    for (int y = 0; y < img.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            int a = qAlpha(line[x]);
            line[x] = qRgba(r, g, b, a);
        }
    }
    return QIcon(QPixmap::fromImage(img));
}


QIcon dayNightToolbarIcon(bool showSun, const QColor &color)
{
    const int size = 48; // 2x HiDPI canvas for 24x24 icon
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    if (showSun) {
        QPen pen(color, 3.2, Qt::SolidLine, Qt::RoundCap);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(24.0, 24.0), 7.5, 7.5);
        for (int i = 0; i < 8; ++i) {
            const qreal angle = i * (3.14159265358979323846 / 4.0);
            const qreal c = std::cos(angle);
            const qreal s = std::sin(angle);
            p.drawLine(QPointF(24.0 + c * 12.0, 24.0 + s * 12.0),
                       QPointF(24.0 + c * 17.0, 24.0 + s * 17.0));
        }
    } else {
        // Crescent moon
        QPainterPath outer;
        outer.addEllipse(QPointF(24.0, 24.0), 13.5, 13.5);
        QPainterPath inner;
        inner.addEllipse(QPointF(30.5, 19.0), 11.5, 11.5);
        QPainterPath moon = outer.subtracted(inner);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawPath(moon);
    }
    p.end();
    pm.setDevicePixelRatio(2.0);
    return QIcon(pm);
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_prefs(new Preferences(this))
    , m_document(new Document(m_prefs, this))
    , m_editor(new Editor(m_prefs, this))
    , m_preview(new PreviewWidget(m_prefs, this))
    , m_splitter(new QSplitter(this))
    , m_easterEgg(new EasterEggWidget(this))
    , m_centralStack(new QStackedWidget(this))
    , m_wordCountLabel(new QLabel(this))
{
    setWindowTitle(QStringLiteral("LgnReader"));
    setAcceptDrops(true);

    // Layout: editor | preview split inside a stacked widget (page 1 = Easter Egg)
    m_editorOnRight = m_prefs->editorOnRight();
    if (m_editorOnRight) {
        m_splitter->addWidget(m_preview);
        m_splitter->addWidget(m_editor);
    } else {
        m_splitter->addWidget(m_editor);
        m_splitter->addWidget(m_preview);
    }
    m_splitter->setStretchFactor(0, 1);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setChildrenCollapsible(false);

    m_centralStack->addWidget(m_splitter);
    m_centralStack->addWidget(m_easterEgg);

    auto *central = new QWidget(this);
    auto *centralLayout = new QVBoxLayout(central);
    centralLayout->setContentsMargins(0, 0, 0, 0);
    centralLayout->setSpacing(0);
    centralLayout->addWidget(m_centralStack, 1);

    m_minimalHint = new QLabel(central);
    m_minimalHint->setObjectName(QStringLiteral("minimalHint"));
    m_minimalHint->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_minimalHint->setTextInteractionFlags(Qt::TextBrowserInteraction);
    m_minimalHint->setCursor(Qt::PointingHandCursor);
    m_minimalHint->setStyleSheet(QStringLiteral(
        "QLabel#minimalHint { color: #839496; background: transparent; padding: 2px 10px; font-size: 11px; }"));
    m_minimalHint->hide();
    connect(m_minimalHint, &QLabel::linkActivated, this, [this](const QString &) {
        setMinimalUi(false);
    });
    centralLayout->addWidget(m_minimalHint);
    setCentralWidget(central);

    connect(m_easterEgg, &EasterEggWidget::restoreEditorRequested, this, [this]() {
        m_editorVisible = true;
        m_modeOverridden = false;
        updatePaneVisibility();
    });
    connect(m_easterEgg, &EasterEggWidget::restorePreviewRequested, this, [this]() {
        m_previewVisible = true;
        m_modeOverridden = false;
        updatePaneVisibility();
    });
    connect(m_easterEgg, &EasterEggWidget::restoreBothRequested, this, [this]() {
        m_editorVisible = true;
        m_previewVisible = true;
        m_modeOverridden = false;
        updatePaneVisibility();
    });

    createActions();
    createMenus();
    createToolBar();
    createStatusBar();
    applyShortcuts();
    restoreWindowState();

    // Set initial 50/50 split if no saved state
    if (m_splitter->sizes().size() == 2 &&
        (m_splitter->sizes().at(0) == 0 || m_splitter->sizes().at(1) == 0)) {
        m_splitter->setSizes({600, 600});
    }

    // Debounce timer for external .md edits (350ms)
    m_externalReloadTimer = new QTimer(this);
    m_externalReloadTimer->setSingleShot(true);
    m_externalReloadTimer->setInterval(350);
    connect(m_externalReloadTimer, &QTimer::timeout,
            this, &MainWindow::performExternalReload);

    // Welcome content for new documents (unmodified via Document::startNew)
    if (m_document->isUntitled()) {
        if (m_prefs->generalShowWelcome()) {
            const QString welcome = welcomeDocumentText();
            m_editor->blockSignals(true);
            m_editor->setPlainText(welcome);
            QTextCursor welcomeCur = m_editor->textCursor();
            welcomeCur.movePosition(QTextCursor::Start);
            m_editor->setTextCursor(welcomeCur);
            m_editor->blockSignals(false);
            m_document->startNew(welcome);
        } else {
            m_editor->blockSignals(true);
            m_editor->clear();
            m_editor->blockSignals(false);
            m_document->startNew();
        }
    }

    // Wire up editor -> document -> preview
    connect(m_editor, &QPlainTextEdit::textChanged, this, &MainWindow::onTextChanged);
    connect(m_document, &Document::htmlReady, this, &MainWindow::onHtmlReady);
    connect(m_document, &Document::titleChanged, this, &MainWindow::updateTitle);
    connect(m_document, &Document::modifiedChanged, this, &MainWindow::updateTitle);
    connect(m_document, &Document::fileChangedExternally, this, &MainWindow::onFileChangedExternally);
    connect(m_editor, &Editor::wordCountChanged, this, &MainWindow::onWordCountChanged);
    connect(m_editor, &Editor::vimStatusChanged, this,
            [this](const QString &, const QString &, int) {
        updateVimModeIndicator();
    });
    connect(m_editor, &Editor::vimExtraInformation, this, [this](const QString &info) {
        if (!info.isEmpty())
            statusBar()->showMessage(info, 4000);
    });
    connect(m_editor, &Editor::vimSaveRequested, this, &MainWindow::onSave);
    connect(m_editor, &Editor::vimCloseRequested, this, [this](bool force) {
        m_forceClose = force;
        close();
        m_forceClose = false;
    });
    connect(m_editor, &Editor::vimSaveAndCloseRequested, this, [this]() {
        onSave();
        if (!m_document->isModified())
            close();
    });

    // Bidirectional scroll sync
    connect(m_editor->verticalScrollBar(), &QScrollBar::valueChanged,
            this, &MainWindow::onEditorScrollChanged);
    connect(m_preview, &PreviewWidget::scrollPositionChanged,
            this, &MainWindow::onPreviewScrollChanged);

    // Checkbox toggle
    connect(m_preview, &PreviewWidget::checkboxToggled,
            this, &MainWindow::onCheckboxToggled);

    // Double-click in preview -> navigate to source
    connect(m_preview, &PreviewWidget::textDoubleClicked,
            this, &MainWindow::onPreviewTextDoubleClicked);

    // Preferences changed (UI dialog or hot-reloaded settings.ini / themes/)
    connect(m_prefs, &Preferences::changed, this, [this]() {
        m_editor->applyPreferences();
        applyEditorSide();
        applyChromeTheme();
        applyPreviewChrome();
        m_document->renderNow();
        applyShortcuts();
        if (m_actToggleVimMode) {
            m_actToggleVimMode->blockSignals(true);
            m_actToggleVimMode->setChecked(m_prefs->editorVimMode());
            m_actToggleVimMode->blockSignals(false);
        }
        if (m_vimBtn) {
            m_vimBtn->blockSignals(true);
            m_vimBtn->setChecked(m_prefs->editorVimMode());
            m_vimBtn->blockSignals(false);
        }
        updateVimModeIndicator();
        updateStatusBarVisibility();
    });
    connect(m_prefs, &Preferences::externalConfigChanged, this, [this]() {
        statusBar()->showMessage(tr("Reloaded configuration / themes"), 3000);
    });

    applyChromeTheme();
    applyPreviewChrome();
    updateVimModeIndicator();
    updateStatusBarVisibility();
    m_prefs->startWatchingConfig();
}

MainWindow::~MainWindow()
{
    saveWindowState();
}

// ---------------------------------------------------------------------------
// File operations & CLI helpers
// ---------------------------------------------------------------------------
void MainWindow::openFile(const QString &path)
{
    if (!maybeSave()) return;

    if (m_document->open(path)) {
        m_editor->blockSignals(true);
        m_editor->setPlainText(m_document->markdown());
        QTextCursor cur = m_editor->textCursor();
        cur.movePosition(QTextCursor::Start);
        m_editor->setTextCursor(cur);
        m_editor->verticalScrollBar()->setValue(0);
        m_editor->blockSignals(false);
        m_lastPreviewScroll = 0.0;
        updateTitle();
    }
}

void MainWindow::applyLaunchMode(LaunchMode mode)
{
    if (mode == LaunchMode::Saved)
        return;

    m_modeOverridden = true;
    switch (mode) {
    case LaunchMode::Split:
        m_editorVisible = true;
        m_previewVisible = true;
        break;
    case LaunchMode::EditorOnly:
        m_editorVisible = true;
        m_previewVisible = false;
        break;
    case LaunchMode::PreviewOnly:
        m_editorVisible = false;
        m_previewVisible = true;
        break;
    case LaunchMode::Saved:
        break;
    }
    updatePaneVisibility();
}

void MainWindow::goToLine(int line)
{
    if (line <= 0)
        return;

    int totalBlocks = qMax(1, m_editor->document()->blockCount());
    int targetBlockIndex = qBound(0, line - 1, totalBlocks - 1);
    QTextBlock block = m_editor->document()->findBlockByNumber(targetBlockIndex);
    if (block.isValid()) {
        QTextCursor cur(block);
        m_editor->setTextCursor(cur);
        m_editor->ensureCursorVisible();
        m_editor->centerCursor();
    }

    qreal fraction = (totalBlocks > 1)
        ? static_cast<qreal>(targetBlockIndex) / static_cast<qreal>(totalBlocks - 1)
        : 0.0;
    m_lastPreviewScroll = fraction;
    QTimer::singleShot(120, this, [this, fraction]() {
        m_preview->setScrollPosition(fraction);
    });
}

void MainWindow::onNew()
{
    if (!maybeSave()) return;
    m_editor->blockSignals(true);
    m_editor->clear();
    m_editor->blockSignals(false);
    m_document->startNew();
    updateTitle();
}

void MainWindow::onOpen()
{
    QString path = QFileDialog::getOpenFileName(this,
        tr("Open Markdown File"), QString(),
        tr("Markdown Files (*.md *.markdown *.mdown *.mkd *.mkdn *.txt);;All Files (*)"));
    if (!path.isEmpty())
        openFile(path);
}

void MainWindow::onSave()
{
    if (m_document->isUntitled())
        onSaveAs();
    else
        m_document->save();
}

void MainWindow::onSaveAs()
{
    QString path = QFileDialog::getSaveFileName(this,
        tr("Save Markdown File"), m_document->fileName(),
        tr("Markdown Files (*.md);;Text Files (*.txt);;All Files (*)"));
    if (!path.isEmpty())
        m_document->saveAs(path);
}

void MainWindow::onExportHtml()
{
    QString path = QFileDialog::getSaveFileName(this,
        tr("Export HTML"), QString(),
        tr("HTML Files (*.html);;All Files (*)"));
    if (path.isEmpty()) return;

    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&file);
        out << m_document->renderer()->renderForExport(
                   m_document->markdown(), m_document->fileName());
    }
}

void MainWindow::onExportPdf()
{
    QString path = QFileDialog::getSaveFileName(this,
        tr("Export PDF"), QString(),
        tr("PDF Files (*.pdf)"));
    if (path.isEmpty()) return;

    m_document->renderNow();
    m_preview->printToPdf(path);
    connect(m_preview, &PreviewWidget::pdfExportFinished, this, [this, path](bool success) {
        if (success)
            statusBar()->showMessage(tr("PDF exported to %1").arg(path), 5000);
        else
            QMessageBox::warning(this, tr("Export Failed"),
                tr("Failed to export PDF."));
    }, Qt::SingleShotConnection);
}

void MainWindow::onFindReplace()
{
    if (!m_findReplace)
        m_findReplace = new FindReplaceDialog(m_editor, this);
    m_findReplace->showWithSelection();
}

void MainWindow::onCopyForAi()
{
    QString selectedText;
    int startLine = 0;
    int endLine = 0;

    QTextCursor cur = m_editor->textCursor();
    if (m_editorVisible && cur.hasSelection()) {
        selectedText = cur.selectedText();
        int selStart = cur.selectionStart();
        int selEnd = cur.selectionEnd();
        QTextBlock startBlock = m_editor->document()->findBlock(selStart);
        QTextBlock endBlock = m_editor->document()->findBlock(qMax(selStart, selEnd - 1));
        startLine = startBlock.blockNumber() + 1;
        endLine = endBlock.blockNumber() + 1;
    } else if (m_previewVisible) {
        QString previewSel = m_preview->selectedText();
        if (!previewSel.trimmed().isEmpty()) {
            selectedText = previewSel;
            auto range = AiContext::locateTextLines(m_document->markdown(), previewSel);
            startLine = range.first;
            endLine = range.second;
        }
    }

    QString formatted = AiContext::formatSnippet(
        m_document->filePath(), selectedText, startLine, endLine);
    QApplication::clipboard()->setText(formatted);

    if (selectedText.trimmed().isEmpty())
        statusBar()->showMessage(tr("Copied file reference for AI"), 3000);
    else
        statusBar()->showMessage(tr("Copied context snippet for AI"), 3000);
}

void MainWindow::onShowShortcuts()
{
    ShortcutsDialog dlg(m_prefs, this);
    dlg.exec();
}

void MainWindow::onOpenConfigFolder()
{
    Preferences::ensureConfigDirectories(m_prefs->configDir());
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_prefs->configDir()));
}

bool MainWindow::maybeSave()
{
    if (!m_document->isModified())
        return true;

    auto ret = QMessageBox::warning(this, tr("LgnReader"),
        tr("The document has been modified.\n"
           "Do you want to save your changes?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);

    if (ret == QMessageBox::Save) {
        onSave();
        return !m_document->isModified();
    }
    return ret == QMessageBox::Discard;
}

// ---------------------------------------------------------------------------
// Editor <-> Document <-> Preview wiring
// ---------------------------------------------------------------------------
void MainWindow::onTextChanged()
{
    m_document->setMarkdown(m_editor->toPlainText());
}

void MainWindow::onHtmlReady(const QString &html)
{
    m_syncingScroll = true;
    applyPreviewChrome();

    qreal restore = m_lastPreviewScroll;
    if (m_prefs->editorSyncScrolling()) {
        QScrollBar *sb = m_editor->verticalScrollBar();
        if (sb->maximum() > 0)
            restore = static_cast<qreal>(sb->value()) / sb->maximum();
    }
    m_lastPreviewScroll = restore;
    m_preview->setScrollPosition(restore);
    m_preview->setHtml(html);

    QTimer::singleShot(40, this, [this, restore]() {
        m_preview->setScrollPosition(restore);
        QTimer::singleShot(40, this, [this]() {
            m_syncingScroll = false;
        });
    });
}

void MainWindow::updateTitle()
{
    m_editor->setPlainTextMode(m_document->isPlainText());
    setWindowTitle(QStringLiteral("%1 — LgnReader").arg(m_document->title()));
}

// ---------------------------------------------------------------------------
// Scroll sync
// ---------------------------------------------------------------------------
void MainWindow::onEditorScrollChanged()
{
    if (m_syncingScroll || !m_prefs->editorSyncScrolling())
        return;

    if (!m_scrollSyncTimer) {
        m_scrollSyncTimer = new QTimer(this);
        m_scrollSyncTimer->setSingleShot(true);
        m_scrollSyncTimer->setInterval(30);
        connect(m_scrollSyncTimer, &QTimer::timeout, this, [this]() {
            if (m_syncingScroll) return;
            m_syncingScroll = true;
            QScrollBar *sb = m_editor->verticalScrollBar();
            if (sb->maximum() > 0) {
                qreal fraction = static_cast<qreal>(sb->value()) / sb->maximum();
                m_lastPreviewScroll = fraction;
                m_preview->setScrollPosition(fraction);
            }
            m_syncingScroll = false;
        });
    }
    m_scrollSyncTimer->start();
}

void MainWindow::onPreviewScrollChanged(qreal fraction)
{
    m_lastPreviewScroll = fraction;

    if (m_syncingScroll || !m_prefs->editorSyncScrolling())
        return;

    m_syncingScroll = true;
    QScrollBar *sb = m_editor->verticalScrollBar();
    sb->setValue(static_cast<int>(fraction * sb->maximum()));
    m_syncingScroll = false;
}

// ---------------------------------------------------------------------------
// Checkbox toggle in preview -> source
// ---------------------------------------------------------------------------
void MainWindow::onCheckboxToggled(int index)
{
    QString updated = MarkdownRenderer::toggleCheckbox(m_document->markdown(), index);

    m_editor->blockSignals(true);
    QTextCursor cur = m_editor->textCursor();
    int pos = cur.position();
    int scrollVal = m_editor->verticalScrollBar()->value();

    m_editor->setPlainText(updated);

    int charCount = m_editor->document()->characterCount();
    if (charCount > 0)
        cur.setPosition(qMin(pos, charCount - 1));
    else
        cur.movePosition(QTextCursor::Start);
    m_editor->setTextCursor(cur);
    m_editor->verticalScrollBar()->setValue(scrollVal);
    m_editor->blockSignals(false);

    m_document->setMarkdown(updated);
}

// ---------------------------------------------------------------------------
// Double-click in preview -> find in source
// ---------------------------------------------------------------------------
void MainWindow::onPreviewTextDoubleClicked(const QString &data)
{
    int sep = data.indexOf(QChar(0x1F));
    QString text = (sep >= 0) ? data.left(sep) : data;
    qreal posFraction = (sep >= 0) ? data.mid(sep + 1).toDouble() : 0.0;

    if (text.isEmpty()) return;

    m_syncingScroll = true;

    int totalChars = m_editor->document()->characterCount();
    int estimatedPos = static_cast<int>(posFraction * totalChars);
    int searchStart = qMax(0, estimatedPos - totalChars / 10);

    QTextCursor cur = m_editor->textCursor();
    cur.setPosition(searchStart);
    m_editor->setTextCursor(cur);

    bool found = false;
    QString searchText = text;
    found = m_editor->find(searchText);

    if (!found && searchText.contains('\n')) {
        searchText = searchText.section('\n', 0, 0).trimmed();
        cur.setPosition(searchStart);
        m_editor->setTextCursor(cur);
        found = m_editor->find(searchText);
    }

    if (!found && searchText.length() > 20) {
        QStringList words = searchText.split(' ', Qt::SkipEmptyParts);
        searchText = words.mid(0, qMin(3, words.size())).join(' ');
        cur.setPosition(searchStart);
        m_editor->setTextCursor(cur);
        found = m_editor->find(searchText);
    }

    if (!found) {
        cur.movePosition(QTextCursor::Start);
        m_editor->setTextCursor(cur);
        found = m_editor->find(searchText);
    }

    if (found) {
        m_editor->ensureCursorVisible();
        m_editor->centerCursor();
    } else {
        QScrollBar *sb = m_editor->verticalScrollBar();
        sb->setValue(static_cast<int>(posFraction * sb->maximum()));
    }

    m_editor->setFocus();
    QTimer::singleShot(150, this, [this]() { m_syncingScroll = false; });
}

// ---------------------------------------------------------------------------
// File watcher (debounced silent auto-reload)
// ---------------------------------------------------------------------------
void MainWindow::onFileChangedExternally()
{
    if (m_externalReloadTimer)
        m_externalReloadTimer->start();
}

void MainWindow::performExternalReload()
{
    if (m_document->isUntitled())
        return;

    if (m_prefs->editorAutoReload() && !m_document->isModified()) {
        int savedScroll = m_editor->verticalScrollBar()->value();
        int savedBlock = m_editor->textCursor().blockNumber();
        qreal savedPreview = m_lastPreviewScroll;

        if (m_document->open(m_document->filePath())) {
            m_editor->blockSignals(true);
            m_editor->setPlainText(m_document->markdown());
            int totalBlocks = qMax(1, m_editor->document()->blockCount());
            QTextBlock blk = m_editor->document()->findBlockByNumber(qBound(0, savedBlock, totalBlocks - 1));
            if (blk.isValid())
                m_editor->setTextCursor(QTextCursor(blk));
            m_editor->verticalScrollBar()->setValue(savedScroll);
            m_editor->blockSignals(false);
            m_lastPreviewScroll = savedPreview;
            updateTitle();
            statusBar()->showMessage(tr("Reloaded from disk"), 3000);
        }
        return;
    }

    auto ret = QMessageBox::information(this, tr("File Changed"),
        tr("The file has been modified outside LgnReader.\n"
           "Do you want to reload it?"),
        QMessageBox::Yes | QMessageBox::No);

    if (ret == QMessageBox::Yes)
        openFile(m_document->filePath());
}

// ---------------------------------------------------------------------------
// Word count
// ---------------------------------------------------------------------------
void MainWindow::onWordCountChanged(int words, int chars)
{
    m_wordCountLabel->setText(
        QStringLiteral("  %1 words  |  %2 characters  ").arg(words).arg(chars));
}

// ---------------------------------------------------------------------------
// Actions, Menus, Toolbar
// ---------------------------------------------------------------------------
void MainWindow::createActions()
{
    m_actToggleEditor = new QAction(tr("Toggle &Editor"), this);
    connect(m_actToggleEditor, &QAction::triggered, this, &MainWindow::onToggleEditor);

    m_actTogglePreview = new QAction(tr("Toggle &Preview"), this);
    connect(m_actTogglePreview, &QAction::triggered, this, &MainWindow::onTogglePreview);

    m_actCopyForAi = new QAction(tr("Copy Context for &AI"), this);
    connect(m_actCopyForAi, &QAction::triggered, this, &MainWindow::onCopyForAi);

    m_actPaste = new QAction(tr("Paste from System &Clipboard"), this);
    connect(m_actPaste, &QAction::triggered, m_editor, &Editor::pasteFromSystemClipboard);

    m_actShowShortcuts = new QAction(tr("Keyboard &Shortcuts..."), this);
    connect(m_actShowShortcuts, &QAction::triggered, this, &MainWindow::onShowShortcuts);

    m_actToggleMinimalUi = new QAction(tr("Toggle &Minimal UI"), this);
    m_actToggleMinimalUi->setCheckable(true);
    connect(m_actToggleMinimalUi, &QAction::triggered, this, &MainWindow::onToggleMinimalUi);

    m_actToggleDayNight = new QAction(tr("Toggle &Day / Night Theme"), this);
    connect(m_actToggleDayNight, &QAction::triggered, this, &MainWindow::onToggleDayNight);

    m_actToggleVimMode = new QAction(tr("&Vim Mode"), this);
    m_actToggleVimMode->setCheckable(true);
    m_actToggleVimMode->setChecked(m_prefs->editorVimMode());
    m_actToggleVimMode->setToolTip(tr("Toggle Vim Mode (FakeVim)"));
    connect(m_actToggleVimMode, &QAction::toggled, this, &MainWindow::onToggleVimMode);

    m_actFormatTable = new QAction(tr("Format &Table"), this);
    connect(m_actFormatTable, &QAction::triggered, this, &MainWindow::onFormatTable);
    m_actFormatAllTables = new QAction(tr("Format &All Tables"), this);
    connect(m_actFormatAllTables, &QAction::triggered, this, &MainWindow::onFormatAllTables);

    m_actNew = new QAction(tr("&New"), this);
    m_actNew->setShortcut(QKeySequence::New);
    connect(m_actNew, &QAction::triggered, this, &MainWindow::onNew);

    m_actOpen = new QAction(tr("&Open..."), this);
    m_actOpen->setShortcut(QKeySequence::Open);
    connect(m_actOpen, &QAction::triggered, this, &MainWindow::onOpen);

    m_actSave = new QAction(tr("&Save"), this);
    m_actSave->setShortcut(QKeySequence::Save);
    connect(m_actSave, &QAction::triggered, this, &MainWindow::onSave);

    m_actSaveAs = new QAction(tr("Save &As..."), this);
    m_actSaveAs->setShortcut(QKeySequence::SaveAs);
    connect(m_actSaveAs, &QAction::triggered, this, &MainWindow::onSaveAs);

    m_actFind = new QAction(tr("&Find and Replace..."), this);
    m_actFind->setShortcut(QKeySequence::Find);
    connect(m_actFind, &QAction::triggered, this, &MainWindow::onFindReplace);

    m_actQuit = new QAction(tr("E&xit"), this);
    m_actQuit->setShortcut(QKeySequence::Quit);
    connect(m_actQuit, &QAction::triggered, qApp, &QApplication::quit);

    m_actPrefs = new QAction(tr("&Preferences..."), this);
    m_actPrefs->setShortcut(QKeySequence(QStringLiteral("Ctrl+,")));
    m_actPrefs->setShortcutContext(Qt::WindowShortcut);
    connect(m_actPrefs, &QAction::triggered, this, &MainWindow::onPreferencesDialog);

    // Window-level shortcuts keep working when the menu bar is hidden in Minimal UI.
    for (QAction *act : {m_actToggleEditor, m_actTogglePreview, m_actCopyForAi, m_actPaste,
                         m_actShowShortcuts, m_actToggleMinimalUi, m_actToggleDayNight,
                         m_actNew, m_actOpen, m_actSave, m_actSaveAs,
                         m_actFind, m_actQuit, m_actPrefs, m_actFormatTable,
                         m_actFormatAllTables}) {
        registerWindowShortcut(act);
    }
}

void MainWindow::registerWindowShortcut(QAction *action)
{
    if (!action)
        return;
    action->setShortcutContext(Qt::WindowShortcut);
    addAction(action);
}

void MainWindow::applyShortcuts()
{
    QString edKey = m_prefs->shortcutToggleEditor();
    QString pvKey = m_prefs->shortcutTogglePreview();
    QString aiKey = m_prefs->shortcutCopyForAi();
    QString pasteKey = m_prefs->shortcutPaste();
    QString shKey = m_prefs->shortcutShowShortcuts();
    QString minKey = m_prefs->shortcutToggleMinimalUi();
    QString dnKey  = m_prefs->shortcutToggleDayNight();
    QString tableKey = m_prefs->shortcutFormatTable();

    if (m_actToggleEditor) {
        m_actToggleEditor->setShortcut(QKeySequence(edKey));
        m_actToggleEditor->setToolTip(tr("Toggle Editor (%1)").arg(edKey));
    }
    if (m_actTogglePreview) {
        m_actTogglePreview->setShortcut(QKeySequence(pvKey));
        m_actTogglePreview->setToolTip(tr("Toggle Preview (%1)").arg(pvKey));
    }
    if (m_actCopyForAi) {
        m_actCopyForAi->setShortcut(QKeySequence(aiKey));
        m_actCopyForAi->setToolTip(tr("Copy Context for AI (%1)").arg(aiKey));
    }
    if (m_actPaste) {
        QList<QKeySequence> pasteSeqs;
        if (!pasteKey.trimmed().isEmpty()) {
            const QKeySequence primary(pasteKey);
            if (!primary.isEmpty())
                pasteSeqs.append(primary);
        }
        const QKeySequence shiftIns(Qt::SHIFT | Qt::Key_Insert);
        if (!pasteSeqs.contains(shiftIns))
            pasteSeqs.append(shiftIns);
        m_actPaste->setShortcuts(pasteSeqs);
        m_actPaste->setToolTip(tr("Paste from System Clipboard (%1 / Shift+Insert)")
                                   .arg(pasteKey.isEmpty() ? tr("unbound") : pasteKey));
    }
    if (m_actShowShortcuts) {
        m_actShowShortcuts->setShortcut(QKeySequence(shKey));
        m_actShowShortcuts->setToolTip(tr("Keyboard Shortcuts (%1)").arg(shKey));
    }
    if (m_actToggleMinimalUi) {
        m_actToggleMinimalUi->setShortcut(QKeySequence(minKey));
        m_actToggleMinimalUi->setToolTip(tr("Toggle Minimal UI (%1)").arg(minKey));
    }
    if (m_actToggleDayNight) {
        m_actToggleDayNight->setShortcut(QKeySequence(dnKey));
        m_actToggleDayNight->setToolTip(tr("Toggle Day / Night Theme (%1)").arg(dnKey));
    }
    if (m_actFormatTable) {
        m_actFormatTable->setShortcut(QKeySequence(tableKey));
        m_actFormatTable->setToolTip(tr("Format Markdown table (%1)").arg(tableKey));
    }
    if (m_layoutToggleEditorAct) {
        m_layoutToggleEditorAct->setText(tr("Toggle Editor (%1)").arg(edKey));
    }
    if (m_layoutTogglePreviewAct) {
        m_layoutTogglePreviewAct->setText(tr("Toggle Preview (%1)").arg(pvKey));
    }
    if (m_easterEgg) {
        m_easterEgg->updateShortcuts(edKey, pvKey, shKey);
    }
    if (m_minimalHint) {
        m_minimalHint->setText(
            tr("Minimal mode · %1 to show menus · %2 shortcuts").arg(minKey, shKey));
    }
}

void MainWindow::createMenus()
{
    // File menu
    QMenu *fileMenu = menuBar()->addMenu(tr("&File"));
    fileMenu->addAction(m_actNew);
    fileMenu->addAction(m_actOpen);
    fileMenu->addSeparator();
    fileMenu->addAction(m_actSave);
    fileMenu->addAction(m_actSaveAs);
    fileMenu->addSeparator();
    fileMenu->addAction(tr("Export &HTML..."), this, &MainWindow::onExportHtml);
    fileMenu->addAction(tr("Export &PDF..."), this, &MainWindow::onExportPdf);
    fileMenu->addSeparator();
    fileMenu->addAction(m_actQuit);

    // Edit menu
    QMenu *editMenu = menuBar()->addMenu(tr("&Edit"));
    editMenu->addAction(tr("&Undo"), m_editor, &QPlainTextEdit::undo, QKeySequence::Undo);
    editMenu->addAction(tr("&Redo"), m_editor, &QPlainTextEdit::redo, QKeySequence::Redo);
    editMenu->addSeparator();
    editMenu->addAction(tr("Cu&t"), m_editor, &QPlainTextEdit::cut, QKeySequence::Cut);
    editMenu->addAction(tr("&Copy"), m_editor, &QPlainTextEdit::copy, QKeySequence::Copy);
    editMenu->addAction(m_actCopyForAi);
    editMenu->addAction(tr("&Paste"), m_editor, &QPlainTextEdit::paste, QKeySequence::Paste);
    editMenu->addAction(m_actPaste);
    editMenu->addAction(tr("Select &All"), m_editor, &QPlainTextEdit::selectAll, QKeySequence::SelectAll);
    editMenu->addSeparator();
    editMenu->addAction(m_actFind);
    editMenu->addSeparator();
    editMenu->addAction(m_actFormatTable);
    editMenu->addAction(m_actFormatAllTables);

    // Format menu
    QMenu *formatMenu = menuBar()->addMenu(tr("F&ormat"));
    formatMenu->addAction(tr("&Bold"), m_editor, &Editor::toggleBold, QKeySequence::Bold);
    formatMenu->addAction(tr("&Italic"), m_editor, &Editor::toggleItalic, QKeySequence::Italic);
    formatMenu->addSeparator();

    QMenu *headerMenu = formatMenu->addMenu(tr("&Heading"));
    for (int i = 1; i <= 6; i++) {
        headerMenu->addAction(tr("H%1").arg(i), m_editor, [this, i]() {
            QTextCursor cur = m_editor->textCursor();
            cur.movePosition(QTextCursor::StartOfBlock);
            QString line = cur.block().text();
            static QRegularExpression headRe(R"(^#{1,6}\s+)");
            auto match = headRe.match(line);
            if (match.hasMatch()) {
                cur.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, match.capturedLength());
                cur.removeSelectedText();
            }
            cur.insertText(QString(i, '#') + " ");
        }, QKeySequence(QStringLiteral("Ctrl+%1").arg(i)));
    }

    formatMenu->addSeparator();
    formatMenu->addAction(tr("Insert &Link"), m_editor, [this]() {
        m_editor->textCursor().insertText("[text](url)");
    }, QKeySequence(tr("Ctrl+L")));
    formatMenu->addAction(tr("Insert I&mage"), m_editor, [this]() {
        m_editor->textCursor().insertText("![alt](url)");
    }, QKeySequence(tr("Ctrl+Shift+I")));
    formatMenu->addAction(tr("Insert &Code Block"), m_editor, [this]() {
        m_editor->textCursor().insertText("```\n\n```");
    });
    formatMenu->addSeparator();
    formatMenu->addAction(m_actFormatTable);
    formatMenu->addAction(m_actFormatAllTables);

    // View menu
    QMenu *viewMenu = menuBar()->addMenu(tr("&View"));
    viewMenu->addAction(m_actToggleEditor);
    viewMenu->addAction(m_actTogglePreview);
    viewMenu->addAction(m_actToggleMinimalUi);
    viewMenu->addAction(m_actToggleDayNight);
    viewMenu->addAction(m_actToggleVimMode);
    viewMenu->addSeparator();
    viewMenu->addAction(m_actShowShortcuts);
    viewMenu->addAction(m_actPrefs);

    // Help menu
    QMenu *helpMenu = menuBar()->addMenu(tr("&Help"));
    helpMenu->addAction(tr("Open &Config Folder"), this, &MainWindow::onOpenConfigFolder);
    helpMenu->addAction(m_actShowShortcuts);
    helpMenu->addSeparator();
    helpMenu->addAction(tr("&About LgnReader"), this, [this]() {
        QMessageBox::about(this, tr("About LgnReader"),
            tr("<h2>LgnReader</h2>"
               "<p>Version %1</p>"
               "<p>Lightweight, AI-native Markdown reader and editor by "
               "<a href=\"https://legion-factory.dev\">Legion Factory</a>.</p>"
               "<p>Fork of WinDown 3000 by Andrew Hofmann (with document-state fix by danielwjohnston), "
               "based on MacDown 3000 by Schuyler Erle and MacDown by Tzu-ping Chung.</p>"
               "<p><a href=\"https://github.com/legion-factory/lgn-reader\">"
               "github.com/legion-factory/lgn-reader</a></p>"
               "<p>Includes FakeVim (Qt Creator Vim engine by The Qt Company / hluk).</p>"
               "<p>Licensed under the GNU General Public License v3.0 (GPL-3.0). "
               "See LICENSE/lgnreader.txt and THIRD_PARTY_NOTICES.md.</p>")
            .arg(QApplication::applicationVersion()));
    });
}

void MainWindow::createToolBar()
{
    QToolBar *toolbar = addToolBar(tr("Formatting"));
    m_toolbar = toolbar;
    toolbar->setObjectName(QStringLiteral("Formatting"));
    toolbar->setMovable(false);
    toolbar->setIconSize(QSize(24, 24));
    toolbar->setToolButtonStyle(Qt::ToolButtonIconOnly);

    auto icon = [](const QString &name) {
        return tintedToolbarIcon(name, QColor(255, 255, 255));
    };
    auto tagIcon = [](QAction *act, const QString &name) {
        if (act) act->setProperty("iconName", name);
        return act;
    };

    tagIcon(toolbar->addAction(icon("shift-left"), tr("Shift Left"), m_editor, &Editor::unindentSelection), "shift-left")
        ->setToolTip(tr("Shift Left"));
    tagIcon(toolbar->addAction(icon("shift-right"), tr("Shift Right"), m_editor, &Editor::indentSelection), "shift-right")
        ->setToolTip(tr("Shift Right"));
    toolbar->addSeparator();

    tagIcon(toolbar->addAction(icon("bold"), tr("Strong"), m_editor, &Editor::toggleBold), "bold")
        ->setToolTip(tr("Strong (Ctrl+B)"));
    tagIcon(toolbar->addAction(icon("italic"), tr("Emphasize"), m_editor, &Editor::toggleItalic), "italic")
        ->setToolTip(tr("Emphasize (Ctrl+I)"));
    tagIcon(toolbar->addAction(icon("underline"), tr("Underline"), [this]() {
        QTextCursor cur = m_editor->textCursor();
        if (cur.hasSelection()) {
            cur.insertText("_" + cur.selectedText() + "_");
        } else {
            cur.insertText("__");
            cur.movePosition(QTextCursor::Left);
            m_editor->setTextCursor(cur);
        }
    }), "underline")->setToolTip(tr("Underline"));
    toolbar->addSeparator();

    auto insertHeading = [this](int level) {
        QTextCursor cur = m_editor->textCursor();
        cur.movePosition(QTextCursor::StartOfBlock);
        QString line = cur.block().text();
        static QRegularExpression headRe(R"(^#{1,6}\s+)");
        auto match = headRe.match(line);
        if (match.hasMatch()) {
            cur.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, match.capturedLength());
            cur.removeSelectedText();
        }
        cur.insertText(QString(level, '#') + " ");
    };
    tagIcon(toolbar->addAction(icon("h1"), tr("Heading 1"), [=]() { insertHeading(1); }), "h1")->setToolTip(tr("Heading 1 (Ctrl+1)"));
    tagIcon(toolbar->addAction(icon("h2"), tr("Heading 2"), [=]() { insertHeading(2); }), "h2")->setToolTip(tr("Heading 2 (Ctrl+2)"));
    tagIcon(toolbar->addAction(icon("h3"), tr("Heading 3"), [=]() { insertHeading(3); }), "h3")->setToolTip(tr("Heading 3 (Ctrl+3)"));
    toolbar->addSeparator();

    tagIcon(toolbar->addAction(icon("ul"), tr("Unordered List"), [this]() {
        QTextCursor cur = m_editor->textCursor();
        cur.movePosition(QTextCursor::StartOfBlock);
        cur.insertText("- ");
    }), "ul")->setToolTip(tr("Unordered List"));
    tagIcon(toolbar->addAction(icon("ol"), tr("Ordered List"), [this]() {
        QTextCursor cur = m_editor->textCursor();
        cur.movePosition(QTextCursor::StartOfBlock);
        cur.insertText("1. ");
    }), "ol")->setToolTip(tr("Ordered List"));
    toolbar->addSeparator();

    tagIcon(toolbar->addAction(icon("blockquote"), tr("Blockquote"), [this]() {
        QTextCursor cur = m_editor->textCursor();
        cur.movePosition(QTextCursor::StartOfBlock);
        cur.insertText("> ");
    }), "blockquote")->setToolTip(tr("Blockquote"));
    tagIcon(toolbar->addAction(icon("code"), tr("Inline Code"), [this]() {
        QTextCursor cur = m_editor->textCursor();
        if (cur.hasSelection()) {
            cur.insertText("`" + cur.selectedText() + "`");
        } else {
            cur.insertText("```\n\n```");
            cur.movePosition(QTextCursor::Up);
            m_editor->setTextCursor(cur);
        }
    }), "code")->setToolTip(tr("Inline Code"));
    tagIcon(toolbar->addAction(icon("link"), tr("Link"), [this]() {
        QTextCursor cur = m_editor->textCursor();
        cur.insertText(cur.hasSelection() ? "[" + cur.selectedText() + "](url)" : "[text](url)");
    }), "link")->setToolTip(tr("Link"));
    tagIcon(toolbar->addAction(icon("image"), tr("Image"), [this]() {
        QTextCursor cur = m_editor->textCursor();
        cur.insertText(cur.hasSelection() ? "![" + cur.selectedText() + "](url)" : "![alt](url)");
    }), "image")->setToolTip(tr("Image"));
    toolbar->addSeparator();

    toolbar->addAction(m_actFormatTable);
    m_actFormatTable->setToolTip(tr("Format Markdown table"));
    tagIcon(toolbar->addAction(icon("copyhtml"), tr("Copy HTML"), [this]() {
        QString html = m_document->renderer()->renderToHtml(m_document->markdown());
        QApplication::clipboard()->setText(html);
        statusBar()->showMessage(tr("HTML copied to clipboard"), 3000);
    }), "copyhtml")->setToolTip(tr("Copy HTML"));

    // Copy for AI button
    auto *copyAiBtn = new QToolButton(toolbar);
    copyAiBtn->setText(tr("Copy AI"));
    copyAiBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    copyAiBtn->setDefaultAction(m_actCopyForAi);
    toolbar->addWidget(copyAiBtn);

    QWidget *spacer = new QWidget;
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    toolbar->addWidget(spacer);

    // Vim mode toggle button (checkable, bidirectionally synced with menu & settings)
    m_vimBtn = new QToolButton(toolbar);
    m_vimBtn->setObjectName(QStringLiteral("vimToggleBtn"));
    m_vimBtn->setText(tr("VIM"));
    m_vimBtn->setCheckable(true);
    m_vimBtn->setChecked(m_prefs->editorVimMode());
    m_vimBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_vimBtn->setToolTip(tr("Toggle Vim Mode (FakeVim)"));
    connect(m_vimBtn, &QToolButton::toggled, this, [this](bool checked) {
        if (m_actToggleVimMode && m_actToggleVimMode->isChecked() != checked)
            m_actToggleVimMode->setChecked(checked);
        else
            onToggleVimMode(checked);
    });
    toolbar->addWidget(m_vimBtn);

    // Day/Night theme toggle button
    m_themeBtn = new QToolButton(toolbar);
    m_themeBtn->setObjectName(QStringLiteral("themeToggleBtn"));
    m_themeBtn->setToolButtonStyle(Qt::ToolButtonIconOnly);
    m_themeBtn->setToolTip(tr("Toggle Day/Night Theme (%1)").arg(m_prefs->shortcutToggleDayNight()));
    connect(m_themeBtn, &QToolButton::clicked, this, &MainWindow::onToggleDayNight);
    toolbar->addWidget(m_themeBtn);

    m_layoutBtn = new QToolButton;
    m_layoutBtn->setIcon(icon("layout"));
    m_layoutBtn->setProperty("iconName", QStringLiteral("layout"));
    m_layoutBtn->setToolTip(tr("Layout"));
    m_layoutBtn->setPopupMode(QToolButton::InstantPopup);
    QMenu *layoutMenu = new QMenu(m_layoutBtn);
    m_layoutToggleEditorAct = tagIcon(layoutMenu->addAction(
        icon("hide-editor"), tr("Toggle Editor"), this, &MainWindow::onToggleEditor), "hide-editor");
    m_layoutTogglePreviewAct = tagIcon(layoutMenu->addAction(
        icon("hide-preview"), tr("Toggle Preview"), this, &MainWindow::onTogglePreview), "hide-preview");
    m_layoutBtn->setMenu(layoutMenu);
    toolbar->addWidget(m_layoutBtn);
}

void MainWindow::createStatusBar()
{
    m_vimModeLabel = new QLabel(this);
    m_vimModeLabel->setObjectName(QStringLiteral("vimModeLabel"));
    m_vimModeLabel->hide();
    statusBar()->addWidget(m_vimModeLabel, 1);

    m_vimStatusDataLabel = new QLabel(this);
    m_vimStatusDataLabel->setObjectName(QStringLiteral("vimStatusDataLabel"));
    m_vimStatusDataLabel->hide();
    statusBar()->addPermanentWidget(m_vimStatusDataLabel);

    m_wordCountLabel->setText(tr("  0 words  |  0 characters  "));
    statusBar()->addPermanentWidget(m_wordCountLabel);
    updateStatusBarVisibility();
}

QString MainWindow::welcomeDocumentText()
{
    return QStringLiteral(
        "# Welcome to LgnReader\n\n"
        "Lightweight, AI-native Markdown reader & editor by "
        "[Legion Factory](https://legion-factory.dev).\n\n"
        "> **Tip:** To stop showing this Welcome document on startup, uncheck "
        "**Show Welcome document on startup** in **Preferences (`Ctrl+,`) → Editor → Behavior**, "
        "or ask your AI agent to set `general/showWelcome=false` in `settings.ini`.\n\n"
        "## Quick Shortcuts\n\n"
        "- **Ctrl+S** — Save file (works in all Vim modes too)\n"
        "- **Ctrl+Shift+V** / **Shift+Insert** — Paste from system clipboard (works in all Vim modes)\n"
        "- **Ctrl+Shift+E** — Toggle Editor pane\n"
        "- **Ctrl+Shift+P** — Toggle Preview pane\n"
        "- **Ctrl+Shift+C** — Copy selected context for AI\n"
        "- **Ctrl+Shift+M** — Toggle Minimal UI\n"
        "- **Ctrl+Shift+T** — Toggle Day / Night theme\n"
        "- **F1** — Open Keyboard Shortcuts cheat sheet\n"
        "- **Ctrl+,** — Preferences\n\n"
        "## Features\n\n"
        "- **Bold**, *italic*, ~~strikethrough~~\n"
        "- Task lists:\n"
        "  - [x] Solarized Dark & custom `themes/`\n"
        "  - [x] Silent auto-reload on external edits\n"
        "  - [x] Text-based `settings.ini` for AI agent customization\n"
        "  - [ ] Open your next Markdown document\n\n"
        "## Code\n\n"
        "```python\nprint(\"Hello from LgnReader 0.2.1!\")\n```\n");
}

bool MainWindow::statusBarShouldBeVisible(bool minimalUi, bool vimEnabled, bool showWordCount)
{
    if (minimalUi)
        return vimEnabled;
    return vimEnabled || showWordCount;
}

void MainWindow::updateStatusBarVisibility()
{
    const bool showVim = m_prefs->editorVimMode();
    const bool showWords = m_prefs->editorShowWordCount() && !m_minimalUi;
    if (m_wordCountLabel)
        m_wordCountLabel->setVisible(showWords);

    if (statusBarShouldBeVisible(m_minimalUi, showVim, m_prefs->editorShowWordCount()))
        statusBar()->show();
    else
        statusBar()->hide();
}

void MainWindow::updateVimModeIndicator()
{
    if (!m_vimModeLabel)
        return;
    const QString label = m_editor->vimStatusText();
    const QString data = m_editor->vimStatusData();
    const bool isError = (m_editor->vimMessageLevel() == 4); // FakeVim::Internal::MessageError

    if (label.isEmpty()) {
        m_vimModeLabel->hide();
    } else {
        m_vimModeLabel->setText(QStringLiteral(" %1 ").arg(label));
        if (m_vimModeLabel->property("vimError").toBool() != isError) {
            m_vimModeLabel->setProperty("vimError", isError);
            m_vimModeLabel->style()->unpolish(m_vimModeLabel);
            m_vimModeLabel->style()->polish(m_vimModeLabel);
        }
        m_vimModeLabel->show();
    }

    if (m_vimStatusDataLabel) {
        if (!m_editor->isVimEnabled() || data.isEmpty()) {
            m_vimStatusDataLabel->hide();
        } else {
            m_vimStatusDataLabel->setText(QStringLiteral(" %1 ").arg(data));
            m_vimStatusDataLabel->show();
        }
    }
}

void MainWindow::applyChromeTheme()
{
    const EditorTheme &theme = m_editor->currentTheme();
    const QColor bg = theme.background.isValid() ? theme.background : QColor(0x00, 0x2b, 0x36);
    const QColor fg = theme.foreground.isValid() ? theme.foreground : QColor(0x83, 0x94, 0x96);
    const bool isDark = bg.lightnessF() < 0.5;

    const QColor surface = isDark ? bg.lighter(118) : bg.darker(104);
    const QColor surfaceHover = isDark ? bg.lighter(138) : bg.darker(111);
    const QColor border = isDark ? bg.lighter(145) : bg.darker(118);
    const QColor fgBright = isDark ? fg.lighter(128) : fg.darker(130);
    const QColor fgMuted = blendChromeColor(fg, bg, 0.72);
    const QColor accent = theme.caret.isValid() ? theme.caret : fgBright;

    setStyleSheet(QStringLiteral(
        "QMainWindow { background-color: %1; }"
        "QMenuBar {"
        "  background-color: %2;"
        "  color: %5;"
        "  border-bottom: 1px solid %4;"
        "  padding: 2px 4px;"
        "}"
        "QMenuBar::item {"
        "  background: transparent;"
        "  color: %5;"
        "  padding: 4px 8px;"
        "  border-radius: 3px;"
        "}"
        "QMenuBar::item:selected, QMenuBar::item:pressed {"
        "  background-color: %3;"
        "  color: %6;"
        "}"
        "QMenu {"
        "  background-color: %2;"
        "  color: %5;"
        "  border: 1px solid %4;"
        "  padding: 4px 0px;"
        "}"
        "QMenu::item {"
        "  padding: 5px 24px 5px 14px;"
        "}"
        "QMenu::item:selected {"
        "  background-color: %3;"
        "  color: %6;"
        "}"
        "QMenu::item:disabled {"
        "  color: %7;"
        "}"
        "QMenu::separator {"
        "  height: 1px;"
        "  background: %4;"
        "  margin: 4px 8px;"
        "}"
        "QToolBar {"
        "  background-color: %2;"
        "  color: %5;"
        "  border: none;"
        "  border-bottom: 1px solid %4;"
        "  spacing: 2px;"
        "  padding: 2px 6px;"
        "}"
        "QToolBar::separator {"
        "  width: 1px;"
        "  background: %4;"
        "  margin: 4px 6px;"
        "}"
        "QToolButton {"
        "  background: transparent;"
        "  color: %5;"
        "  border: none;"
        "  border-radius: 3px;"
        "  padding: 3px 6px;"
        "}"
        "QToolButton:hover, QToolButton:pressed, QToolButton:checked {"
        "  background-color: %3;"
        "  color: %6;"
        "}"
        "QToolButton#vimToggleBtn {"
        "  font-family: Consolas, 'Cascadia Mono', monospace;"
        "  font-weight: bold;"
        "  font-size: 11px;"
        "  padding: 3px 8px;"
        "  border: 1px solid %4;"
        "  border-radius: 3px;"
        "}"
        "QToolButton#vimToggleBtn:checked {"
        "  background-color: %3;"
        "  color: %8;"
        "  border: 1px solid %8;"
        "}"
        "QStatusBar {"
        "  background-color: %2;"
        "  color: %7;"
        "  border-top: 1px solid %4;"
        "}"
        "QStatusBar::item { border: none; }"
        "QStatusBar QLabel { color: %7; background: transparent; }"
        "QLabel#vimModeLabel {"
        "  color: %8;"
        "  font-weight: bold;"
        "  font-family: Consolas, 'Cascadia Mono', monospace;"
        "  padding: 1px 8px;"
        "}"
        "QLabel#vimModeLabel[vimError=\"true\"] {"
        "  color: #dc322f;"
        "}"
        "QLabel#vimStatusDataLabel {"
        "  color: %5;"
        "  font-family: Consolas, 'Cascadia Mono', monospace;"
        "  padding: 1px 6px;"
        "}"
        "QSplitter::handle {"
        "  background-color: %4;"
        "  width: 1px;"
        "  height: 1px;"
        "}"
        "QLabel#minimalHint {"
        "  color: %7;"
        "  background-color: %1;"
        "  padding: 2px 10px;"
        "  font-size: 11px;"
        "}"
        "QStatusBar QLabel#vimModeLabel, QStatusBar QLabel#vimStatusDataLabel {"
        "  background: transparent;"
        "}"
    ).arg(
        bg.name(),
        surface.name(),
        surfaceHover.name(),
        border.name(),
        fg.name(),
        fgBright.name(),
        fgMuted.name(),
        accent.name()
    ));

    // Re-tint toolbar icons to stay high-contrast on both dark and light themes
    const QColor iconTint = fgBright;
    if (m_toolbar) {
        for (QAction *act : m_toolbar->actions()) {
            const QString iconName = act->property("iconName").toString();
            if (!iconName.isEmpty())
                act->setIcon(tintedToolbarIcon(iconName, iconTint));
        }
    }
    if (m_themeBtn) {
        // Show sun icon when currently in dark/night mode (click -> Day), moon in light/day mode (click -> Night)
        m_themeBtn->setIcon(dayNightToolbarIcon(isDark, iconTint));
        m_themeBtn->setToolTip(tr("Toggle Day/Night Theme (%1)").arg(m_prefs->shortcutToggleDayNight()));
    }
    if (m_layoutBtn) {
        const QString iconName = m_layoutBtn->property("iconName").toString();
        if (!iconName.isEmpty())
            m_layoutBtn->setIcon(tintedToolbarIcon(iconName, iconTint));
    }
    for (QAction *act : {m_layoutToggleEditorAct, m_layoutTogglePreviewAct}) {
        if (!act) continue;
        const QString iconName = act->property("iconName").toString();
        if (!iconName.isEmpty())
            act->setIcon(tintedToolbarIcon(iconName, iconTint));
    }

    // Update Easter Egg theme synchronously
    if (m_easterEgg)
        m_easterEgg->applyTheme(theme, m_prefs->editorStyleName());
}

// ---------------------------------------------------------------------------
// View toggles & Easter Egg
// ---------------------------------------------------------------------------
void MainWindow::updatePaneVisibility()
{
    if (!m_editorVisible && !m_previewVisible) {
        if (m_centralStack->currentWidget() != m_easterEgg) {
            m_easterEgg->prepareForShow();
        }
        m_centralStack->setCurrentWidget(m_easterEgg);
    } else {
        m_centralStack->setCurrentWidget(m_splitter);
        m_editor->setVisible(m_editorVisible);
        m_preview->setVisible(m_previewVisible);
    }
}

void MainWindow::applyLaunchTheme(LaunchTheme theme)
{
    if (theme == LaunchTheme::Day) {
        m_prefs->applyDayTheme();
    } else if (theme == LaunchTheme::Night) {
        m_prefs->applyNightTheme();
    }
}

void MainWindow::onToggleDayNight()
{
    const bool nowNight = m_prefs->toggleDayNightTheme();
    const QString label = nowNight
        ? tr("Night theme (%1)").arg(m_prefs->nightEditorTheme())
        : tr("Day theme (%1)").arg(m_prefs->dayEditorTheme());
    statusBar()->showMessage(tr("Switched to %1").arg(label), 3000);
}

void MainWindow::onToggleVimMode(bool enabled)
{
    if (m_prefs->editorVimMode() != enabled)
        m_prefs->setEditorVimMode(enabled);
    updateStatusBarVisibility();
    updateVimModeIndicator();
}

void MainWindow::onFormatTable()
{
    m_editor->formatTableAtCursor();
}

void MainWindow::onFormatAllTables()
{
    m_editor->formatAllTables();
}

void MainWindow::applyEditorSide()
{
    const bool onRight = m_prefs->editorOnRight();
    if (onRight == m_editorOnRight && m_splitter->indexOf(m_editor) >= 0)
        return;
    m_editorOnRight = onRight;
    if (onRight)
        m_splitter->insertWidget(0, m_preview);
    else
        m_splitter->insertWidget(0, m_editor);
}

void MainWindow::applyPreviewChrome()
{
    if (!m_preview || !m_document || !m_document->renderer())
        return;
    m_preview->setStyleKey(m_document->renderer()->previewStyleKey());
    m_preview->setPreviewBackground(m_document->renderer()->previewBackgroundColor());
}

void MainWindow::onToggleEditor()
{
    m_editorVisible = !m_editorVisible;
    m_modeOverridden = false;
    updatePaneVisibility();
}

void MainWindow::onTogglePreview()
{
    m_previewVisible = !m_previewVisible;
    m_modeOverridden = false;
    updatePaneVisibility();
}

void MainWindow::onToggleMinimalUi()
{
    setMinimalUi(!m_minimalUi);
}

void MainWindow::setMinimalUi(bool minimal)
{
    m_minimalUi = minimal;
    m_minimalOverridden = false;
    applyMinimalUi();
}

void MainWindow::applyLaunchMinimal(bool minimal)
{
    if (!minimal)
        return;
    m_minimalUi = true;
    m_minimalOverridden = true;
    applyMinimalUi();
}

void MainWindow::applyMinimalUi()
{
    if (m_actToggleMinimalUi)
        m_actToggleMinimalUi->setChecked(m_minimalUi);

    menuBar()->setVisible(!m_minimalUi);
    if (m_toolbar)
        m_toolbar->setVisible(!m_minimalUi);

    if (m_minimalUi) {
        updateStatusBarVisibility();
        if (m_minimalHint) {
            QString minKey = m_prefs->shortcutToggleMinimalUi();
            QString shKey = m_prefs->shortcutShowShortcuts();
            m_minimalHint->setText(
                QStringLiteral("<a href=\"restore\" style=\"color:#839496; text-decoration:none;\">%1</a>")
                    .arg(tr("Minimal mode · %1 to show menus · %2 shortcuts").arg(minKey, shKey)));
            m_minimalHint->show();
        }
    } else {
        if (m_minimalHint)
            m_minimalHint->hide();
        updateStatusBarVisibility();
    }
}

// ---------------------------------------------------------------------------
// Preferences dialog
// ---------------------------------------------------------------------------
void MainWindow::onPreferencesDialog()
{
    PreferencesDialog dialog(m_prefs, this);
    dialog.exec();
}

// ---------------------------------------------------------------------------
// Window state persistence (stored in settings.ini)
// ---------------------------------------------------------------------------
void MainWindow::restoreWindowState()
{
    QByteArray geom = m_prefs->windowGeometry();
    if (!geom.isEmpty())
        restoreGeometry(geom);
    QByteArray st = m_prefs->windowState();
    if (!st.isEmpty())
        restoreState(st);
    QByteArray split = m_prefs->windowSplitterState();
    if (!split.isEmpty())
        m_splitter->restoreState(split);

    m_editorVisible = m_prefs->windowEditorVisible();
    m_previewVisible = m_prefs->windowPreviewVisible();
    updatePaneVisibility();

    if (!m_minimalOverridden)
        m_minimalUi = m_prefs->windowMinimalUi();
    applyMinimalUi();
}

void MainWindow::saveWindowState()
{
    m_prefs->setWindowGeometry(saveGeometry());
    m_prefs->setWindowState(saveState());
    m_prefs->setWindowSplitterState(m_splitter->saveState());
    if (!m_modeOverridden) {
        m_prefs->setWindowEditorVisible(m_editorVisible);
        m_prefs->setWindowPreviewVisible(m_previewVisible);
    }
    if (!m_minimalOverridden)
        m_prefs->setWindowMinimalUi(m_minimalUi);
    m_prefs->sync();
}

// ---------------------------------------------------------------------------
// Close / drag-drop
// ---------------------------------------------------------------------------
void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_forceClose || maybeSave()) {
        saveWindowState();
        event->accept();
    } else {
        event->ignore();
    }
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls())
        event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent *event)
{
    const QList<QUrl> urls = event->mimeData()->urls();
    if (!urls.isEmpty())
        openFile(urls.first().toLocalFile());
}
