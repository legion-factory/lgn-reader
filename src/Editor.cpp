#include "Editor.h"
#include "EditorLayout.h"
#include "MarkdownTableFormatter.h"
#include "Preferences.h"

#include <fakevim/fakevimactions.h>
#include <fakevim/fakevimhandler.h>

#include <QAbstractAnimation>
#include <QApplication>
#include <QContextMenuEvent>
#include <QEasingCurve>
#include <QKeyEvent>
#include <QMenu>
#include <QApplication>
#include <QClipboard>
#include <QKeySequence>
#include <QMimeData>
#include <QEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>
#include <QPropertyAnimation>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextLayout>
#include <QTimer>
#include <QWheelEvent>
#include <QWidget>

class LineNumberArea : public QWidget
{
public:
    explicit LineNumberArea(Editor *editor)
        : QWidget(editor)
        , m_editor(editor)
    {
    }

    QSize sizeHint() const override
    {
        return QSize(m_editor->lineNumberAreaWidth(), 0);
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        m_editor->lineNumberAreaPaintEvent(event);
    }

private:
    Editor *m_editor;
};

Editor::Editor(Preferences *prefs, QWidget *parent)
    : QPlainTextEdit(parent)
    , m_highlighter(new MarkdownHighlighter(prefs, document()))
    , m_prefs(prefs)
    , m_wordCountTimer(new QTimer(this))
{
    setLineWrapMode(QPlainTextEdit::WidgetWidth);
    setTabStopDistance(fontMetrics().horizontalAdvance(' ') * 4);
    setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    verticalScrollBar()->setSingleStep(qMax(8, fontMetrics().height() / 2));

    m_lineNumberArea = new LineNumberArea(this);
    m_scrollAnim = new QPropertyAnimation(verticalScrollBar(), "value", this);
    m_scrollAnim->setDuration(140);
    m_scrollAnim->setEasingCurve(QEasingCurve::OutCubic);

    m_wordCountTimer->setSingleShot(true);
    m_wordCountTimer->setInterval(300);
    connect(m_wordCountTimer, &QTimer::timeout, this, &Editor::updateWordCount);
    connect(this, &QPlainTextEdit::textChanged, this, [this]() {
        m_wordCountTimer->start();
    });
    connect(this, &QPlainTextEdit::blockCountChanged, this, [this](int) {
        updateEditorChrome();
    });
    connect(this, &QPlainTextEdit::updateRequest, this, [this](const QRect &rect, int dy) {
        updateLineNumberArea(rect, dy);
    });
    connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int) {
        if (m_lineNumberArea && m_lineNumbersVisible)
            m_lineNumberArea->update();
    });
    connect(this, &QPlainTextEdit::cursorPositionChanged, this, [this]() {
        if (m_lineNumberArea && m_lineNumbersVisible)
            m_lineNumberArea->update();
    });

    applyPreferences();
}

Editor::~Editor()
{
    teardownFakeVim();
}

void Editor::applyTheme(const EditorTheme &theme)
{
    m_currentTheme = theme;
    m_highlighter->setTheme(theme);

    // Apply the stylesheet BEFORE the palette.
    // Re-setting a stylesheet re-polishes the widget and restores the
    // palette from the style, which wiped a palette applied just before it.
    // That is why a theme change only became visible after restarting.
    // Putting the theme colors in the stylesheet also keeps them after polish.
    setStyleSheet(QStringLiteral(
        "QPlainTextEdit { background-color: %1; color: %2;"
        " selection-background-color: %3; selection-color: %4; }")
        .arg(theme.background.name(),
             theme.foreground.name(),
             theme.selectionBackground.name(),
             theme.selectionForeground.name()));

    QPalette pal = palette();
    pal.setColor(QPalette::Base, theme.background);
    pal.setColor(QPalette::Text, theme.foreground);
    pal.setColor(QPalette::Highlight, theme.selectionBackground);
    pal.setColor(QPalette::HighlightedText, theme.selectionForeground);
    setPalette(pal);
    if (viewport()) {
        QPalette vp = viewport()->palette();
        vp.setColor(QPalette::Base, theme.background);
        vp.setColor(QPalette::Text, theme.foreground);
        viewport()->setPalette(vp);
        viewport()->setAutoFillBackground(true);
    }
    if (m_lineNumberArea)
        m_lineNumberArea->update();
}

void Editor::applyPreferences()
{
    setFont(m_prefs->editorFont());
    setTabStopDistance(fontMetrics().horizontalAdvance(' ') * 4);

    applyLineSpacing();

    m_lineNumbersVisible = m_prefs->editorShowLineNumbers();
    if (m_lineNumberArea)
        m_lineNumberArea->setVisible(m_lineNumbersVisible);

    updateEditorChrome();

    // Load and apply theme (custom themes/<name>.style overrides built-in resources)
    QString themePath = Preferences::resolveEditorThemePath(
        m_prefs->editorStyleName(), m_prefs->configDir());
    if (themePath.isEmpty())
        themePath = QStringLiteral(":/themes/%1.style").arg(m_prefs->editorStyleName());
    EditorTheme theme = EditorTheme::load(themePath);
    applyTheme(theme);
    setVimEnabled(m_prefs->editorVimMode());
}

// ---------------------------------------------------------------------------
// Key handling
// ---------------------------------------------------------------------------
void Editor::keyPressEvent(QKeyEvent *event)
{
    // Tab / Shift+Tab for indent/unindent
    if (event->key() == Qt::Key_Tab || event->key() == Qt::Key_Backtab) {
        handleTab((event->modifiers() & Qt::ShiftModifier) || event->key() == Qt::Key_Backtab);
        return;
    }

    // Enter: smart list continuation
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        handleReturn();
        return;
    }

    // Backspace: remove matching bracket
    if (event->key() == Qt::Key_Backspace) {
        handleBackspace();
        return;
    }

    // Auto-close brackets/quotes
    if (m_prefs->editorCompleteMatchingCharacters()) {
        QChar ch = event->text().isEmpty() ? QChar() : event->text().at(0);
        if (ch == '(' || ch == '[' || ch == '{') {
            QChar closing = (ch == '(') ? ')' : (ch == '[') ? ']' : '}';
            insertMatchingChar(ch, closing);
            return;
        }
        if (ch == '"' || ch == '\'' || ch == '`') {
            QTextCursor cur = textCursor();
            if (cur.hasSelection()) {
                wrapSelection(QString(ch), QString(ch));
                return;
            }
            // Check if next char is the same closing char — skip over it
            if (!cur.atEnd()) {
                QChar next = document()->characterAt(cur.position());
                if (next == ch) {
                    cur.movePosition(QTextCursor::Right);
                    setTextCursor(cur);
                    return;
                }
            }
            insertMatchingChar(ch, ch);
            return;
        }
        // Skip over closing brackets
        if (ch == ')' || ch == ']' || ch == '}') {
            QTextCursor cur = textCursor();
            if (!cur.atEnd()) {
                QChar next = document()->characterAt(cur.position());
                if (next == ch) {
                    cur.movePosition(QTextCursor::Right);
                    setTextCursor(cur);
                    return;
                }
            }
        }
    }

    // Bold: Ctrl+B
    if (event->key() == Qt::Key_B && (event->modifiers() & Qt::ControlModifier)) {
        wrapSelection("**", "**");
        return;
    }
    // Italic: Ctrl+I
    if (event->key() == Qt::Key_I && (event->modifiers() & Qt::ControlModifier)) {
        wrapSelection("*", "*");
        return;
    }

    QPlainTextEdit::keyPressEvent(event);
}

void Editor::setPlainTextMode(bool plain)
{
    m_plainTextMode = plain;
    m_highlighter->setPlainText(plain);
}

void Editor::handleReturn()
{
    if (m_plainTextMode) {
        QTextCursor cur = textCursor();
        cur.insertText(QStringLiteral("\n"));
        setTextCursor(cur);
        return;
    }
    QTextCursor cur = textCursor();
    QString line = cur.block().text();

    // Check for list continuation
    static QRegularExpression unorderedRe(R"(^(\s*)([-*+])\s)");
    static QRegularExpression orderedRe(R"(^(\s*)(\d+)\.\s)");
    static QRegularExpression taskRe(R"(^(\s*[-*+]\s+)\[[ xX]\]\s)");
    static QRegularExpression blockquoteRe(R"(^(\s*>+\s*))");

    QRegularExpressionMatch match;

    // Empty list item -> remove the bullet and stop the list
    static QRegularExpression emptyListRe(R"(^(\s*[-*+]\s+(\[[ xX]\]\s+)?)$)");
    static QRegularExpression emptyOrderedRe(R"(^(\s*\d+\.\s+)$)");
    if ((match = emptyListRe.match(line)).hasMatch() ||
        (match = emptyOrderedRe.match(line)).hasMatch()) {
        cur.movePosition(QTextCursor::StartOfBlock, QTextCursor::MoveAnchor);
        cur.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        cur.removeSelectedText();
        cur.insertText("\n");
        setTextCursor(cur);
        return;
    }

    // Task list continuation
    if ((match = taskRe.match(line)).hasMatch()) {
        cur.insertText("\n" + match.captured(1) + "[ ] ");
        setTextCursor(cur);
        return;
    }

    // Ordered list continuation with auto-increment
    if ((match = orderedRe.match(line)).hasMatch()) {
        QString indent = match.captured(1);
        int num = match.captured(2).toInt();
        if (m_prefs->editorAutoIncrementNumberedLists())
            num++;
        cur.insertText(QStringLiteral("\n%1%2. ").arg(indent).arg(num));
        setTextCursor(cur);
        return;
    }

    // Unordered list continuation
    if ((match = unorderedRe.match(line)).hasMatch()) {
        cur.insertText(QStringLiteral("\n%1%2 ").arg(match.captured(1), match.captured(2)));
        setTextCursor(cur);
        return;
    }

    // Blockquote continuation
    if ((match = blockquoteRe.match(line)).hasMatch()) {
        cur.insertText("\n" + match.captured(1));
        setTextCursor(cur);
        return;
    }

    QKeyEvent returnEvent(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
    QPlainTextEdit::keyPressEvent(&returnEvent);
}

void Editor::handleTab(bool shift)
{
    QTextCursor cur = textCursor();

    if (cur.hasSelection()) {
        // Indent/unindent selected lines
        int start = cur.selectionStart();
        int end = cur.selectionEnd();
        cur.setPosition(start);
        cur.movePosition(QTextCursor::StartOfBlock);
        cur.setPosition(end, QTextCursor::KeepAnchor);
        cur.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);

        QString selected = cur.selectedText();
        // QTextCursor uses unicode paragraph separator
        QStringList lines = selected.split(QChar(0x2029));

        for (int i = 0; i < lines.size(); i++) {
            if (shift) {
                if (lines[i].startsWith("    "))
                    lines[i] = lines[i].mid(4);
                else if (lines[i].startsWith("\t"))
                    lines[i] = lines[i].mid(1);
            } else {
                lines[i] = "    " + lines[i];
            }
        }

        cur.insertText(lines.join(QChar(0x2029)));
    } else {
        if (shift) return;
        if (m_prefs->editorConvertTabs())
            cur.insertText("    ");
        else
            cur.insertText("\t");
    }
}

void Editor::toggleBold()
{
    toggleWrap("**", "**");
}

void Editor::toggleItalic()
{
    toggleWrap("*", "*");
}

void Editor::indentSelection()
{
    handleTab(false);
}

void Editor::unindentSelection()
{
    handleTab(true);
}

void Editor::handleBackspace()
{
    if (m_prefs->editorCompleteMatchingCharacters()) {
        QTextCursor cur = textCursor();
        if (!cur.atStart() && !cur.atEnd() && !cur.hasSelection()) {
            QChar prev = document()->characterAt(cur.position() - 1);
            QChar next = document()->characterAt(cur.position());
            bool isMatchingPair = (prev == '(' && next == ')') ||
                                  (prev == '[' && next == ']') ||
                                  (prev == '{' && next == '}') ||
                                  (prev == '"' && next == '"') ||
                                  (prev == '\'' && next == '\'') ||
                                  (prev == '`' && next == '`');
            if (isMatchingPair) {
                cur.deleteChar();         // delete closing
                cur.deletePreviousChar(); // delete opening
                setTextCursor(cur);
                return;
            }
        }
    }

    QKeyEvent bsEvent(QEvent::KeyPress, Qt::Key_Backspace, Qt::NoModifier);
    QPlainTextEdit::keyPressEvent(&bsEvent);
}

void Editor::insertMatchingChar(QChar opening, QChar closing)
{
    QTextCursor cur = textCursor();
    if (cur.hasSelection()) {
        wrapSelection(QString(opening), QString(closing));
    } else {
        cur.insertText(QString(opening) + QString(closing));
        cur.movePosition(QTextCursor::Left);
        setTextCursor(cur);
    }
}

void Editor::toggleWrap(const QString &before, const QString &after)
{
    QTextCursor cur = textCursor();
    if (cur.hasSelection()) {
        int start = cur.selectionStart();
        int end = cur.selectionEnd();
        QString selected = cur.selectedText();

        // Check if selection is already wrapped — unwrap it
        if (selected.startsWith(before) && selected.endsWith(after) &&
            selected.length() > before.length() + after.length()) {
            QString inner = selected.mid(before.length(),
                                         selected.length() - before.length() - after.length());
            cur.insertText(inner);
            cur.setPosition(start);
            cur.setPosition(start + inner.length(), QTextCursor::KeepAnchor);
            setTextCursor(cur);
            return;
        }

        // Check if text around the selection has the markers — unwrap
        QString fullText = toPlainText();
        int beforeStart = start - before.length();
        int afterEnd = end + after.length();
        if (beforeStart >= 0 && afterEnd <= fullText.length() &&
            fullText.mid(beforeStart, before.length()) == before &&
            fullText.mid(end, after.length()) == after) {
            cur.setPosition(beforeStart);
            cur.setPosition(afterEnd, QTextCursor::KeepAnchor);
            cur.insertText(selected);
            cur.setPosition(beforeStart);
            cur.setPosition(beforeStart + selected.length(), QTextCursor::KeepAnchor);
            setTextCursor(cur);
            return;
        }
    }
    // Not already wrapped — wrap it
    wrapSelection(before, after);
}

void Editor::wrapSelection(const QString &before, const QString &after)
{
    QTextCursor cur = textCursor();
    if (!cur.hasSelection()) {
        cur.insertText(before + after);
        cur.movePosition(QTextCursor::Left, QTextCursor::MoveAnchor, after.length());
        setTextCursor(cur);
        return;
    }
    int start = cur.selectionStart();
    int end = cur.selectionEnd();
    QString selected = cur.selectedText();
    cur.insertText(before + selected + after);
    // Re-select the wrapped text
    cur.setPosition(start + before.length());
    cur.setPosition(start + before.length() + selected.length(), QTextCursor::KeepAnchor);
    setTextCursor(cur);
}

void Editor::insertFromMimeData(const QMimeData *source)
{
    // Smart paste: if clipboard contains a URL and there's a selection, make a link
    if (!m_plainTextMode && source->hasText() && textCursor().hasSelection()) {
        QString text = source->text().trimmed();
        static QRegularExpression urlRe(R"(^https?://.+)");
        if (urlRe.match(text).hasMatch()) {
            wrapSelection("[", QStringLiteral("](%1)").arg(text));
            return;
        }
    }
    QPlainTextEdit::insertFromMimeData(source);
}

// ---------------------------------------------------------------------------
// Word count
// ---------------------------------------------------------------------------
int Editor::wordCount() const
{
    QString text = toPlainText();
    if (text.isEmpty()) return 0;
    static QRegularExpression ws(R"(\s+)");
    return text.split(ws, Qt::SkipEmptyParts).count();
}

int Editor::charCount() const
{
    return toPlainText().length();
}

void Editor::updateWordCount()
{
    emit wordCountChanged(wordCount(), charCount());
}

// ---------------------------------------------------------------------------
// FakeVim integration
// ---------------------------------------------------------------------------
void Editor::setVimEnabled(bool enabled)
{
    if (enabled) {
        if (!m_fakeVim)
            setupFakeVim();
    } else {
        if (m_fakeVim)
            teardownFakeVim();
    }
}

namespace {

bool keyEventMatchesSequence(const QKeyEvent *event, const QKeySequence &seq)
{
    if (!event || seq.isEmpty() || seq.count() != 1)
        return false;
    const Qt::KeyboardModifiers mods = event->modifiers() & ~Qt::KeypadModifier;
    const QKeyCombination pressed(mods, static_cast<Qt::Key>(event->key()));
    return seq[0] == pressed;
}

class VimBypassFilter : public QObject
{
public:
    explicit VimBypassFilter(Editor *editor)
        : QObject(editor)
        , m_editor(editor)
    {}

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override
    {
        if (obj != m_editor || !m_editor->isVimEnabled())
            return false;

        if (ev->type() == QEvent::ShortcutOverride) {
            auto *kev = static_cast<QKeyEvent *>(ev);
            if (m_editor->isVimBypassShortcut(kev)) {
                // Stop FakeVim from accepting ShortcutOverride so Qt's QAction fires.
                ev->ignore();
                return true;
            }
            return false;
        }

        if (ev->type() == QEvent::KeyPress) {
            auto *kev = static_cast<QKeyEvent *>(ev);
            if (m_editor->isVimSaveShortcut(kev)) {
                emit m_editor->vimSaveRequested();
                return true;
            }
            if (m_editor->isVimPasteShortcut(kev)) {
                m_editor->pasteFromSystemClipboard();
                return true;
            }
        }

        return false;
    }

private:
    Editor *m_editor;
};

} // namespace

QList<QKeySequence> Editor::vimBypassShortcuts() const
{
    QList<QKeySequence> list;
    list.append(QKeySequence(QKeySequence::Save));
    if (m_prefs) {
        const QString pasteKey = m_prefs->shortcutPaste().trimmed();
        if (!pasteKey.isEmpty()) {
            const QKeySequence seq(pasteKey);
            if (!seq.isEmpty())
                list.append(seq);
        }
    } else {
        list.append(QKeySequence(QStringLiteral("Ctrl+Shift+V")));
    }
    const QKeySequence shiftIns(Qt::SHIFT | Qt::Key_Insert);
    if (!list.contains(shiftIns))
        list.append(shiftIns);
    return list;
}

bool Editor::isVimSaveShortcut(const QKeyEvent *event) const
{
    return keyEventMatchesSequence(event, QKeySequence(QKeySequence::Save));
}

bool Editor::isVimPasteShortcut(const QKeyEvent *event) const
{
    const QKeySequence shiftIns(Qt::SHIFT | Qt::Key_Insert);
    if (keyEventMatchesSequence(event, shiftIns))
        return true;
    const QString pasteKey = m_prefs ? m_prefs->shortcutPaste().trimmed()
                                     : QStringLiteral("Ctrl+Shift+V");
    if (!pasteKey.isEmpty()) {
        const QKeySequence seq(pasteKey);
        if (!seq.isEmpty() && keyEventMatchesSequence(event, seq))
            return true;
    }
    return false;
}

bool Editor::isVimBypassShortcut(const QKeyEvent *event) const
{
    return isVimSaveShortcut(event) || isVimPasteShortcut(event);
}

void Editor::pasteFromSystemClipboard()
{
    const QClipboard *cb = QApplication::clipboard();
    if (!cb)
        return;
    const QString clipText = cb->text(QClipboard::Clipboard);
    if (clipText.isEmpty())
        return;

    if (!m_fakeVim) {
        QPlainTextEdit::paste();
        return;
    }

    if (m_vimInsertMode) {
        QTextCursor cur = textCursor();
        cur.insertText(clipText);
        setTextCursor(cur);
        return;
    }

    // Normal mode: paste after cursor. Visual mode: replace selection and return to Normal.
    m_fakeVim->handleInput(QStringLiteral("\"+p"));
}

void Editor::setupFakeVim()
{
    using namespace FakeVim::Internal;

    m_vimCommandBuffer.clear();
    m_vimStatusData.clear();
    m_vimMessageLevel = MessageMode;
    m_vimInsertMode = false;
    m_vimHasBlockSelection = false;

    m_fakeVim = new FakeVimHandler(this, this);

    m_fakeVim->commandBufferChanged.set(
        [this](const QString &contents, int cursorPos, int /*anchorPos*/, int messageLevel) {
            m_vimMessageLevel = messageLevel;
            if (cursorPos >= 0 && cursorPos <= contents.size()) {
                m_vimCommandBuffer = contents.left(cursorPos)
                    + QChar(0x2759) // medium vertical bar cursor
                    + contents.mid(cursorPos);
            } else {
                m_vimCommandBuffer = contents;
            }
            emit vimStatusChanged(vimStatusText(), m_vimStatusData, m_vimMessageLevel);
        });

    m_fakeVim->statusDataChanged.set([this](const QString &text) {
        m_vimStatusData = text;
        emit vimStatusChanged(vimStatusText(), m_vimStatusData, m_vimMessageLevel);
    });

    m_fakeVim->extraInformationChanged.set([this](const QString &text) {
        emit vimExtraInformation(text);
    });

    m_fakeVim->highlightMatches.set([this](const QString &needle) {
        highlightVimMatches(needle);
    });

    m_fakeVim->selectionChanged.set([this](const QList<QTextEdit::ExtraSelection> &selections) {
        m_vimExtraSelections = selections;
        updateVimExtraSelections();
    });

    m_fakeVim->handleExCommandRequested.set([this](bool *handled, const ExCommand &cmd) {
        handleVimExCommand(handled, cmd);
    });

    m_fakeVim->requestSetBlockSelection.set([this](const QTextCursor &tc) {
        handleVimBlockSelection(tc);
    });

    m_fakeVim->requestDisableBlockSelection.set([this]() {
        disableVimBlockSelection();
    });

    m_fakeVim->requestHasBlockSelection.set([this](bool *on) {
        if (on)
            *on = m_vimHasBlockSelection;
    });

    m_fakeVim->modeChanged.set([this](bool insertMode) {
        m_vimInsertMode = insertMode;
        if (insertMode) {
            setCursorWidth(2);
        } else {
            const int charW = qMax(7, fontMetrics().horizontalAdvance(QLatin1Char('M')));
            setCursorWidth(charW);
        }
        emit vimStatusChanged(vimStatusText(), m_vimStatusData, m_vimMessageLevel);
    });

    // Configure FakeVim options
    m_fakeVim->handleCommand(QStringLiteral("set nopasskeys"));
    m_fakeVim->handleCommand(QStringLiteral("set nopasscontrolkey"));
    m_fakeVim->handleCommand(QStringLiteral("set expandtab"));
    m_fakeVim->handleCommand(QStringLiteral("set shiftwidth=4"));
    m_fakeVim->handleCommand(QStringLiteral("set tabstop=4"));
    m_fakeVim->handleCommand(QStringLiteral("set autoindent"));
    m_fakeVim->handleCommand(QStringLiteral("set smartindent"));
    m_fakeVim->handleCommand(QStringLiteral("set hlsearch"));
    m_fakeVim->handleCommand(QStringLiteral("set incsearch"));
    m_fakeVim->handleCommand(QStringLiteral("set showcmd"));
    m_fakeVim->handleCommand(QStringLiteral("set backspace=indent,eol,start"));

    m_fakeVim->installEventFilter();
    m_fakeVim->setupWidget();

    // Install bypass filter on qApp so it always runs BEFORE FakeVim even after
    // FakeVim removes and re-installs its own object event filter on mode changes.
    m_vimBypassFilter = new VimBypassFilter(this);
    if (QCoreApplication *app = QCoreApplication::instance())
        app->installEventFilter(m_vimBypassFilter);
    else
        installEventFilter(m_vimBypassFilter);

    const int charW = qMax(7, fontMetrics().horizontalAdvance(QLatin1Char('M')));
    setCursorWidth(charW);

    emit vimStatusChanged(vimStatusText(), m_vimStatusData, m_vimMessageLevel);
}

void Editor::teardownFakeVim()
{
    if (!m_fakeVim)
        return;

    if (m_vimBypassFilter) {
        if (QCoreApplication *app = QCoreApplication::instance())
            app->removeEventFilter(m_vimBypassFilter);
        removeEventFilter(m_vimBypassFilter);
        delete m_vimBypassFilter;
        m_vimBypassFilter = nullptr;
    }

    disconnect(this, &QPlainTextEdit::selectionChanged,
               this, &Editor::updateVimBlockSelection);

    m_fakeVim->restoreWidget(4);
    m_fakeVim->disconnectFromEditor();
    delete m_fakeVim;
    m_fakeVim = nullptr;

    m_vimCommandBuffer.clear();
    m_vimStatusData.clear();
    m_vimMessageLevel = 0;
    m_vimInsertMode = false;
    m_vimHasBlockSelection = false;
    m_vimSearchSelections.clear();
    m_vimBlockSelections.clear();
    m_vimClearSelections.clear();
    m_vimExtraSelections.clear();

    setExtraSelections({});
    setOverwriteMode(false);
    setCursorWidth(1);

    emit vimStatusChanged(QString(), QString(), 0);
}

QString Editor::vimStatusText() const
{
    if (!m_fakeVim)
        return QString();
    if (!m_vimCommandBuffer.isEmpty())
        return m_vimCommandBuffer;
    return m_vimInsertMode ? QStringLiteral("-- INSERT --") : QStringLiteral("-- NORMAL --");
}

void Editor::updateVimExtraSelections()
{
    QList<QTextEdit::ExtraSelection> all;
    all.reserve(m_vimClearSelections.size() + m_vimSearchSelections.size()
                + m_vimBlockSelections.size() + m_vimExtraSelections.size());
    all.append(m_vimClearSelections);
    all.append(m_vimSearchSelections);
    all.append(m_vimBlockSelections);
    all.append(m_vimExtraSelections);
    setExtraSelections(all);
}

void Editor::highlightVimMatches(const QString &pattern)
{
    m_vimSearchSelections.clear();
    if (pattern.isEmpty()) {
        updateVimExtraSelections();
        return;
    }

    QTextEdit::ExtraSelection sel;
    const bool isDark = m_currentTheme.background.isValid() && m_currentTheme.background.lightnessF() < 0.5;
    sel.format.setBackground(isDark ? QColor(0xb5, 0x89, 0x00) : QColor(0xff, 0xe5, 0x7f));
    sel.format.setForeground(isDark ? QColor(0x00, 0x2b, 0x36) : QColor(0x00, 0x00, 0x00));

    QRegularExpression re(pattern);
    if (!re.isValid()) {
        updateVimExtraSelections();
        return;
    }

    QTextDocument *doc = document();
    QTextCursor cur = doc->find(re);
    int a = cur.position();
    while (!cur.isNull()) {
        if (cur.hasSelection()) {
            sel.cursor = cur;
            m_vimSearchSelections.append(sel);
        } else {
            cur.movePosition(QTextCursor::NextCharacter);
        }
        cur = doc->find(re, cur);
        int b = cur.position();
        if (a == b) {
            cur.movePosition(QTextCursor::NextCharacter);
            cur = doc->find(re, cur);
            b = cur.position();
            if (a == b)
                break;
        }
        a = b;
    }

    updateVimExtraSelections();
}

void Editor::handleVimBlockSelection(const QTextCursor &tc)
{
    m_vimHasBlockSelection = true;
    m_vimBlockSelections.clear();
    m_vimClearSelections.clear();

    const QPalette pal = palette();
    QTextCursor cur = tc;

    QTextEdit::ExtraSelection clearSel;
    clearSel.format.setBackground(pal.color(QPalette::Base));
    clearSel.format.setForeground(pal.color(QPalette::Text));
    clearSel.cursor = cur;
    m_vimClearSelections.append(clearSel);

    QTextEdit::ExtraSelection blockSel;
    blockSel.format.setBackground(pal.color(QPalette::Highlight));
    blockSel.format.setForeground(pal.color(QPalette::HighlightedText));

    const int from = cur.positionInBlock();
    const int to = cur.anchor() - cur.document()->findBlock(cur.anchor()).position();
    const int minPos = qMin(cur.position(), cur.anchor());
    const int maxPos = qMax(cur.position(), cur.anchor());
    for (QTextBlock block = cur.document()->findBlock(minPos);
         block.isValid() && block.position() <= maxPos; block = block.next()) {
        cur.setPosition(block.position() + qMin(from, block.length() - 1));
        cur.setPosition(block.position() + qMin(to, block.length() - 1), QTextCursor::KeepAnchor);
        blockSel.cursor = cur;
        m_vimBlockSelections.append(blockSel);
    }

    disconnect(this, &QPlainTextEdit::selectionChanged,
               this, &Editor::updateVimBlockSelection);
    setTextCursor(tc);
    connect(this, &QPlainTextEdit::selectionChanged,
            this, &Editor::updateVimBlockSelection);

    updateVimExtraSelections();
}

void Editor::disableVimBlockSelection()
{
    m_vimHasBlockSelection = false;
    m_vimBlockSelections.clear();
    m_vimClearSelections.clear();
    disconnect(this, &QPlainTextEdit::selectionChanged,
               this, &Editor::updateVimBlockSelection);
    updateVimExtraSelections();
}

void Editor::updateVimBlockSelection()
{
    if (m_vimHasBlockSelection)
        handleVimBlockSelection(textCursor());
}

void Editor::handleVimExCommand(bool *handled, const FakeVim::Internal::ExCommand &cmd)
{
    if (!handled)
        return;

    if (cmd.matches(QStringLiteral("wq"), QStringLiteral("wq"))
        || cmd.matches(QStringLiteral("x"), QStringLiteral("xit"))) {
        emit vimSaveAndCloseRequested();
        *handled = true;
        return;
    }

    if (cmd.matches(QStringLiteral("w"), QStringLiteral("write"))) {
        emit vimSaveRequested();
        *handled = true;
        return;
    }

    if (cmd.matches(QStringLiteral("q"), QStringLiteral("quit"))) {
        emit vimCloseRequested(cmd.hasBang);
        *handled = true;
        return;
    }

    *handled = false;
}

// ---------------------------------------------------------------------------
// Line numbers, centered column, table formatting, smooth scrolling
// ---------------------------------------------------------------------------
int Editor::lineNumberAreaWidth() const
{
    if (!m_lineNumbersVisible)
        return 0;
    return EditorLayout::lineNumberGutterWidth(
        fontMetrics().horizontalAdvance(QLatin1Char('9')),
        qMax(1, blockCount()));
}

void Editor::updateEditorChrome()
{
    const int gutter = lineNumberAreaWidth();
    const EditorLayout layout = EditorLayout::compute(
        width(),
        m_prefs ? m_prefs->editorHorizontalInset() : 15,
        m_prefs ? m_prefs->editorVerticalInset() : 30,
        gutter,
        m_prefs && m_prefs->editorWidthLimited(),
        m_prefs ? m_prefs->editorMaximumWidth() : 800);

    m_textColumnLeft = layout.textColumnLeft;
    m_textColumnWidth = layout.textColumnWidth;
    setViewportMargins(layout.leftMargin, layout.topMargin, layout.rightMargin, 0);

    if (m_lineNumberArea) {
        m_lineNumberArea->setVisible(m_lineNumbersVisible && gutter > 0);
        // Sit immediately left of the text column so a centered width limit
        // keeps the gutter attached to the text instead of the window edge.
        const int gutterX = qMax(0, layout.leftMargin - gutter);
        m_lineNumberArea->setGeometry(gutterX, 0, gutter, height());
        m_lineNumberArea->raise();
        m_lineNumberArea->update();
    }
}

void Editor::updateLineNumberArea(const QRect &rect, int dy)
{
    Q_UNUSED(rect);
    Q_UNUSED(dy);
    if (!m_lineNumberArea || !m_lineNumbersVisible)
        return;
    // The gutter covers the whole editor, including the top inset, while
    // update rectangles are relative to the viewport. Repaint this narrow
    // strip instead of shifting its pixels or invalidating the wrong rows.
    m_lineNumberArea->update();
}

void Editor::lineNumberAreaPaintEvent(QPaintEvent *event)
{
    if (!m_lineNumbersVisible)
        return;

    QPainter painter(m_lineNumberArea);
    const QColor bg = m_currentTheme.background.isValid()
        ? m_currentTheme.background
        : palette().color(QPalette::Base);
    const QColor fg = m_currentTheme.foreground.isValid()
        ? m_currentTheme.foreground
        : palette().color(QPalette::Text);
    const bool isDark = bg.lightnessF() < 0.5;
    const QColor gutterBg = isDark ? bg.lighter(112) : bg.darker(104);
    QColor numberFg = fg;
    numberFg.setAlpha(isDark ? 200 : 190);
    const QColor currentFg = isDark ? fg.lighter(130) : fg.darker(140);

    painter.fillRect(event->rect(), gutterBg);

    QTextBlock block = firstVisibleBlock();
    if (!block.isValid())
        return;

    // Block geometry is relative to the viewport, which is moved down by the
    // vertical inset and the frame. The gutter starts at the top of the editor.
    const int viewportTop = viewport()->y() - m_lineNumberArea->y();
    const QRect visibleRect(0, viewportTop, m_lineNumberArea->width(), viewport()->height());
    const QRect clip = event->rect().intersected(visibleRect);
    if (clip.isEmpty())
        return;
    painter.setClipRect(clip);

    const int current = textCursor().blockNumber();
    painter.setFont(font());

    qreal top = viewportTop + blockBoundingGeometry(block).translated(contentOffset()).top();
    while (block.isValid() && top <= clip.bottom()) {
        // One number per logical block, at its first line, even when wrapped.
        const qreal bottom = top + blockBoundingRect(block).height();
        if (block.isVisible() && bottom >= clip.top()) {
            qreal lineTop = top;
            const QTextLayout *layout = block.layout();
            if (layout && layout->lineCount() > 0)
                lineTop += layout->lineAt(0).y();

            painter.setPen(block.blockNumber() == current ? currentFg : numberFg);
            painter.drawText(0, qRound(lineTop), m_lineNumberArea->width() - 6,
                             fontMetrics().height(),
                             Qt::AlignRight | Qt::AlignVCenter,
                             QString::number(block.blockNumber() + 1));
        }
        block = block.next();
        top = bottom;
    }
}

void Editor::applyLineSpacing()
{
    if (!m_prefs)
        return;
    const qreal spacing = m_prefs->editorLineSpacing();
    if (qFuzzyCompare(m_appliedLineSpacing + 1.0, spacing + 1.0) && m_appliedLineSpacing >= 0.0)
        return;

    blockSignals(true);
    QTextBlockFormat blockFmt;
    blockFmt.setLineHeight(spacing, QTextBlockFormat::LineDistanceHeight);
    QTextCursor cur = textCursor();
    cur.select(QTextCursor::Document);
    cur.mergeBlockFormat(blockFmt);
    blockSignals(false);
    m_appliedLineSpacing = spacing;
}

void Editor::replaceDocumentTextPreservingUndo(const QString &text)
{
    if (toPlainText() == text)
        return;
    QTextCursor cur = textCursor();
    const int pos = cur.position();
    cur.beginEditBlock();
    cur.select(QTextCursor::Document);
    cur.insertText(text);
    cur.endEditBlock();
    const int maxPos = qMax(0, document()->characterCount() - 1);
    cur.setPosition(qMin(pos, maxPos));
    setTextCursor(cur);
}

void Editor::formatTableAtCursor()
{
    const int line = textCursor().blockNumber();
    replaceDocumentTextPreservingUndo(
        MarkdownTableFormatter::formatTableAtLine(toPlainText(), line));
}

void Editor::formatAllTables()
{
    replaceDocumentTextPreservingUndo(
        MarkdownTableFormatter::formatAllTables(toPlainText()));
}

void Editor::resizeEvent(QResizeEvent *event)
{
    QPlainTextEdit::resizeEvent(event);
    updateEditorChrome();
}

void Editor::changeEvent(QEvent *event)
{
    QPlainTextEdit::changeEvent(event);
    if (event->type() == QEvent::FontChange)
        updateEditorChrome();
}

void Editor::wheelEvent(QWheelEvent *event)
{
    QScrollBar *sb = verticalScrollBar();
    if (!sb || sb->maximum() <= 0) {
        QPlainTextEdit::wheelEvent(event);
        return;
    }

    int pixelDelta = event->pixelDelta().y();
    if (pixelDelta == 0) {
        const int angle = event->angleDelta().y();
        if (angle == 0) {
            QPlainTextEdit::wheelEvent(event);
            return;
        }
        // Convert wheel notches into a pixel distance based on line height.
        pixelDelta = (angle / 120) * qMax(24, fontMetrics().height() * 3);
    }

    const int target = qBound(sb->minimum(), sb->value() - pixelDelta, sb->maximum());
    if (m_scrollAnim) {
        if (m_scrollAnim->state() == QAbstractAnimation::Running)
            m_scrollAnim->stop();
        m_scrollAnim->setStartValue(sb->value());
        m_scrollAnim->setEndValue(target);
        m_scrollAnim->start();
    } else {
        sb->setValue(target);
    }
    event->accept();
}

void Editor::contextMenuEvent(QContextMenuEvent *event)
{
    QMenu *menu = createStandardContextMenu();
    menu->addSeparator();
    menu->addAction(tr("Format table"), this, &Editor::formatTableAtCursor);
    menu->addAction(tr("Format all tables"), this, &Editor::formatAllTables);
    menu->exec(event->globalPos());
    delete menu;
}
