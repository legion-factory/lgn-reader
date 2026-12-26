#include "Editor.h"
#include "Preferences.h"

#include <QKeyEvent>
#include <QMimeData>
#include <QRegularExpression>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTimer>
#include <QPalette>

Editor::Editor(Preferences *prefs, QWidget *parent)
    : QPlainTextEdit(parent)
    , m_prefs(prefs)
    , m_highlighter(new MarkdownHighlighter(prefs, document()))
    , m_wordCountTimer(new QTimer(this))
{
    setLineWrapMode(QPlainTextEdit::WidgetWidth);
    setTabStopDistance(fontMetrics().horizontalAdvance(' ') * 4);

    m_wordCountTimer->setSingleShot(true);
    m_wordCountTimer->setInterval(300);
    connect(m_wordCountTimer, &QTimer::timeout, this, &Editor::updateWordCount);
    connect(this, &QPlainTextEdit::textChanged, this, [this]() {
        m_wordCountTimer->start();
    });

    applyPreferences();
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
}

void Editor::applyPreferences()
{
    setFont(m_prefs->editorFont());
    setTabStopDistance(fontMetrics().horizontalAdvance(' ') * 4);

    // Line spacing — applied via default block format (matches MacDown's NSParagraphStyle)
    // Block signals to prevent triggering re-renders during formatting
    blockSignals(true);
    QTextBlockFormat blockFmt;
    blockFmt.setLineHeight(m_prefs->editorLineSpacing(), QTextBlockFormat::LineDistanceHeight);
    QTextCursor cur = textCursor();
    cur.select(QTextCursor::Document);
    cur.mergeBlockFormat(blockFmt);
    blockSignals(false);

    // Margins (matches MacDown's textContainerInset)
    int h = m_prefs->editorHorizontalInset();
    int v = m_prefs->editorVerticalInset();
    setViewportMargins(h, v, h, 0);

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
    if (handleVimKeyPress(event))
        return;

    // Tab / Shift+Tab for indent/unindent
    if (event->key() == Qt::Key_Tab || event->key() == Qt::Key_Backtab) {
        handleTab(event->modifiers() & Qt::ShiftModifier || event->key() == Qt::Key_Backtab);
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

void Editor::handleReturn()
{
    QTextCursor cur = textCursor();
    QString line = cur.block().text();

    // Check for list continuation
    static QRegularExpression unorderedRe(R"(^(\s*)([-*+])\s)");
    static QRegularExpression orderedRe(R"(^(\s*)(\d+)\.\s)");
    static QRegularExpression taskRe(R"(^(\s*[-*+]\s+)\[[ xX]\]\s)");
    static QRegularExpression blockquoteRe(R"(^(\s*>+\s*))");

    QRegularExpressionMatch match;

    // Empty list item → remove the bullet and stop the list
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
                cur.deleteChar();       // delete closing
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
    if (source->hasText() && textCursor().hasSelection()) {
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
// Vim-lite mode
// ---------------------------------------------------------------------------
void Editor::setVimEnabled(bool enabled)
{
    if (enabled && m_vimMode == VimMode::Disabled) {
        m_vimPendingKey = QChar();
        setVimMode(VimMode::Normal);
    } else if (!enabled && m_vimMode != VimMode::Disabled) {
        m_vimPendingKey = QChar();
        setVimMode(VimMode::Disabled);
    } else {
        updateVimCursorWidth();
    }
}

void Editor::setVimMode(VimMode mode)
{
    if (m_vimMode == mode) {
        updateVimCursorWidth();
        return;
    }
    m_vimMode = mode;
    m_vimPendingKey = QChar();
    updateVimCursorWidth();
    emit vimModeChanged(m_vimMode);
}

void Editor::updateVimCursorWidth()
{
    if (m_vimMode == VimMode::Normal ||
        m_vimMode == VimMode::Visual ||
        m_vimMode == VimMode::VisualLine) {
        int w = fontMetrics().horizontalAdvance(QLatin1Char('M'));
        setCursorWidth(qMax(8, w));
    } else {
        setCursorWidth(1);
    }
}

QString Editor::vimModeLabel() const
{
    switch (m_vimMode) {
    case VimMode::Normal:     return QStringLiteral("-- NORMAL --");
    case VimMode::Insert:     return QStringLiteral("-- INSERT --");
    case VimMode::Visual:     return QStringLiteral("-- VISUAL --");
    case VimMode::VisualLine: return QStringLiteral("-- VISUAL LINE --");
    case VimMode::Disabled:
    default:                  return QString();
    }
}

int Editor::visibleLineCount() const
{
    int lh = fontMetrics().lineSpacing();
    if (lh <= 0 || !viewport())
        return 20;
    return qMax(2, viewport()->height() / lh);
}

void Editor::updateVisualSelection(int targetPos)
{
    QTextCursor cur = textCursor();
    if (m_vimMode == VimMode::VisualLine) {
        QTextBlock b1 = document()->findBlock(m_vimVisualAnchor);
        QTextBlock b2 = document()->findBlock(targetPos);
        if (!b1.isValid() || !b2.isValid())
            return;
        if (b1.blockNumber() <= b2.blockNumber()) {
            cur.setPosition(b1.position());
            cur.setPosition(b2.position() + b2.text().length(), QTextCursor::KeepAnchor);
        } else {
            cur.setPosition(b1.position() + b1.text().length());
            cur.setPosition(b2.position(), QTextCursor::KeepAnchor);
        }
    } else {
        cur.setPosition(m_vimVisualAnchor);
        cur.setPosition(targetPos, QTextCursor::KeepAnchor);
    }
    setTextCursor(cur);
}

void Editor::vimDeleteCurrentLine()
{
    QTextCursor cur = textCursor();
    QTextBlock blk = cur.block();
    m_vimRegister = blk.text();
    m_vimRegisterLinewise = true;

    cur.beginEditBlock();
    cur.movePosition(QTextCursor::StartOfBlock);
    if (blk.next().isValid()) {
        cur.movePosition(QTextCursor::NextBlock, QTextCursor::KeepAnchor);
    } else if (blk.previous().isValid()) {
        cur.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        cur.removeSelectedText();
        cur.deletePreviousChar(); // remove preceding newline
        cur.movePosition(QTextCursor::StartOfBlock);
        cur.endEditBlock();
        setTextCursor(cur);
        return;
    } else {
        cur.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
    }
    cur.removeSelectedText();
    cur.endEditBlock();
    setTextCursor(cur);
}

void Editor::vimYankCurrentLine()
{
    m_vimRegister = textCursor().block().text();
    m_vimRegisterLinewise = true;
}

void Editor::vimPaste(bool before)
{
    if (m_vimRegister.isEmpty() && !m_vimRegisterLinewise)
        return;

    QTextCursor cur = textCursor();
    cur.beginEditBlock();
    if (m_vimRegisterLinewise) {
        if (before) {
            cur.movePosition(QTextCursor::StartOfBlock);
            int insertStart = cur.position();
            cur.insertText(m_vimRegister + QLatin1Char('\n'));
            cur.setPosition(insertStart);
        } else {
            cur.movePosition(QTextCursor::EndOfBlock);
            cur.insertText(QLatin1Char('\n') + m_vimRegister);
            cur.movePosition(QTextCursor::StartOfBlock);
        }
    } else {
        if (!before && !cur.atBlockEnd())
            cur.movePosition(QTextCursor::Right);
        cur.insertText(m_vimRegister);
    }
    cur.endEditBlock();
    setTextCursor(cur);
}

bool Editor::applyVimMotion(QKeyEvent *event, QTextCursor &cur, QTextCursor::MoveMode moveMode)
{
    const Qt::KeyboardModifiers mods = event->modifiers();
    const int key = event->key();
    const QString txt = event->text();

    // Ctrl+D / Ctrl+U (half-page down/up)
    if (mods == Qt::ControlModifier && (key == Qt::Key_D || key == Qt::Key_U)) {
        int half = qMax(1, visibleLineCount() / 2);
        auto op = (key == Qt::Key_D) ? QTextCursor::Down : QTextCursor::Up;
        cur.movePosition(op, moveMode, half);
        return true;
    }

    if (mods & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))
        return false;

    if ((key == Qt::Key_H && !(mods & Qt::ShiftModifier)) || key == Qt::Key_Left) {
        if (!cur.atBlockStart())
            cur.movePosition(QTextCursor::Left, moveMode);
        return true;
    }
    if ((key == Qt::Key_L && !(mods & Qt::ShiftModifier)) || key == Qt::Key_Right) {
        if (!cur.atBlockEnd())
            cur.movePosition(QTextCursor::Right, moveMode);
        return true;
    }
    if ((key == Qt::Key_J && !(mods & Qt::ShiftModifier)) || key == Qt::Key_Down) {
        const int col = cur.positionInBlock();
        QTextBlock next = cur.block().next();
        if (next.isValid()) {
            const int targetCol = qMin(col, next.text().size());
            cur.setPosition(next.position() + targetCol, moveMode);
        }
        return true;
    }
    if ((key == Qt::Key_K && !(mods & Qt::ShiftModifier)) || key == Qt::Key_Up) {
        const int col = cur.positionInBlock();
        QTextBlock prev = cur.block().previous();
        if (prev.isValid()) {
            const int targetCol = qMin(col, prev.text().size());
            cur.setPosition(prev.position() + targetCol, moveMode);
        }
        return true;
    }
    if (txt == QStringLiteral("0") || key == Qt::Key_Home) {
        cur.movePosition(QTextCursor::StartOfBlock, moveMode);
        return true;
    }
    if (txt == QStringLiteral("^")) {
        cur.movePosition(QTextCursor::StartOfBlock, moveMode);
        const QString line = cur.block().text();
        int idx = 0;
        while (idx < line.size() && line.at(idx).isSpace())
            ++idx;
        cur.setPosition(cur.block().position() + idx, moveMode);
        return true;
    }
    if (txt == QStringLiteral("$") || key == Qt::Key_End) {
        cur.movePosition(QTextCursor::EndOfBlock, moveMode);
        return true;
    }
    if (txt == QStringLiteral("w")) {
        cur.movePosition(QTextCursor::NextWord, moveMode);
        return true;
    }
    if (txt == QStringLiteral("b")) {
        cur.movePosition(QTextCursor::PreviousWord, moveMode);
        return true;
    }
    if (txt == QStringLiteral("e")) {
        // Advance past current char if already at end of a word, then jump to word end
        if (!cur.atEnd())
            cur.movePosition(QTextCursor::Right, moveMode);
        while (!cur.atEnd() && document()->characterAt(cur.position()).isSpace())
            cur.movePosition(QTextCursor::Right, moveMode);
        cur.movePosition(QTextCursor::EndOfWord, moveMode);
        return true;
    }
    if ((key == Qt::Key_G && (mods & Qt::ShiftModifier)) || txt == QStringLiteral("G")) {
        cur.movePosition(QTextCursor::End, moveMode);
        cur.movePosition(QTextCursor::StartOfBlock, moveMode);
        return true;
    }
    return false;
}

bool Editor::handleVimKeyPress(QKeyEvent *event)
{
    if (m_vimMode == VimMode::Disabled)
        return false;

    const int key = event->key();
    const Qt::KeyboardModifiers mods = event->modifiers();
    const QString txt = event->text();

    // Insert mode: only Esc returns to Normal; all other keys behave normally.
    if (m_vimMode == VimMode::Insert) {
        if (key == Qt::Key_Escape) {
            QTextCursor cur = textCursor();
            if (!cur.atBlockStart()) {
                cur.movePosition(QTextCursor::Left);
                setTextCursor(cur);
            }
            setVimMode(VimMode::Normal);
            return true;
        }
        return false;
    }

    // Visual / VisualLine mode
    if (m_vimMode == VimMode::Visual || m_vimMode == VimMode::VisualLine) {
        if (key == Qt::Key_Escape ||
            (m_vimMode == VimMode::Visual && key == Qt::Key_V && !(mods & Qt::ShiftModifier)) ||
            (m_vimMode == VimMode::VisualLine && ((key == Qt::Key_V && (mods & Qt::ShiftModifier)) || txt == QStringLiteral("V")))) {
            QTextCursor cur = textCursor();
            cur.clearSelection();
            setTextCursor(cur);
            setVimMode(VimMode::Normal);
            return true;
        }

        // Pending 'g' -> 'gg' in Visual mode
        if (m_vimPendingKey == QLatin1Char('g')) {
            m_vimPendingKey = QChar();
            if (txt == QStringLiteral("g")) {
                updateVisualSelection(0);
                return true;
            }
        }
        if (txt == QStringLiteral("g") && !(mods & (Qt::ControlModifier | Qt::AltModifier))) {
            m_vimPendingKey = QLatin1Char('g');
            return true;
        }

        // Yank or Delete selection
        if ((txt == QStringLiteral("y") || txt == QStringLiteral("d") || txt == QStringLiteral("x")) &&
            !(mods & (Qt::ControlModifier | Qt::AltModifier))) {
            QTextCursor cur = textCursor();
            const bool isLine = (m_vimMode == VimMode::VisualLine);
            m_vimRegister = cur.selectedText();
            // QTextCursor::selectedText() uses U+2029 for paragraph separators
            m_vimRegister.replace(QChar(0x2029), QLatin1Char('\n'));
            m_vimRegisterLinewise = isLine;

            if (txt == QStringLiteral("d") || txt == QStringLiteral("x")) {
                cur.beginEditBlock();
                if (isLine) {
                    int endPos = cur.selectionEnd();
                    int startPos = cur.selectionStart();
                    cur.setPosition(startPos);
                    cur.setPosition(endPos, QTextCursor::KeepAnchor);
                    cur.removeSelectedText();
                    // Clean up the leftover newline if present
                    if (!cur.atEnd() && document()->characterAt(cur.position()) == QChar(0x2029)) {
                        cur.deleteChar();
                    } else if (cur.position() > 0 && document()->characterAt(cur.position() - 1) == QChar(0x2029)) {
                        cur.deletePreviousChar();
                        cur.movePosition(QTextCursor::StartOfBlock);
                    }
                } else {
                    cur.removeSelectedText();
                }
                cur.endEditBlock();
            } else {
                cur.clearSelection();
            }
            setTextCursor(cur);
            setVimMode(VimMode::Normal);
            return true;
        }

        // Motions extend selection from active cursor end
        QTextCursor probe = textCursor();
        probe.setPosition(probe.position());
        if (applyVimMotion(event, probe, QTextCursor::MoveAnchor)) {
            updateVisualSelection(probe.position());
            return true;
        }

        // Allow app shortcuts (Ctrl+S, Ctrl+Shift+*, etc.) to pass through
        if (mods & (Qt::ControlModifier | Qt::AltModifier))
            return false;
        return true;
    }

    // Normal mode
    if (key == Qt::Key_Escape) {
        m_vimPendingKey = QChar();
        QTextCursor cur = textCursor();
        if (cur.hasSelection()) {
            cur.clearSelection();
            setTextCursor(cur);
        }
        return true;
    }

    // Ctrl+R -> Redo
    if (mods == Qt::ControlModifier && key == Qt::Key_R) {
        m_vimPendingKey = QChar();
        redo();
        return true;
    }

    // Motions (includes Ctrl+D / Ctrl+U)
    if (m_vimPendingKey.isNull()) {
        QTextCursor cur = textCursor();
        if (applyVimMotion(event, cur, QTextCursor::MoveAnchor)) {
            setTextCursor(cur);
            return true;
        }
    }

    // Let other Ctrl/Alt shortcuts (Ctrl+S, Ctrl+Shift+E, Ctrl+Shift+T, Ctrl+,, F1, etc.) through
    if (mods & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))
        return false;

    // Two-key sequences: gg, dd, yy
    if (!m_vimPendingKey.isNull()) {
        const QChar first = m_vimPendingKey;
        m_vimPendingKey = QChar();
        if (first == QLatin1Char('g') && txt == QStringLiteral("g")) {
            QTextCursor cur = textCursor();
            cur.movePosition(QTextCursor::Start);
            setTextCursor(cur);
            return true;
        }
        if (first == QLatin1Char('d') && txt == QStringLiteral("d")) {
            vimDeleteCurrentLine();
            return true;
        }
        if (first == QLatin1Char('y') && txt == QStringLiteral("y")) {
            vimYankCurrentLine();
            return true;
        }
        return true;
    }

    if (txt == QStringLiteral("g") || txt == QStringLiteral("d") || txt == QStringLiteral("y")) {
        m_vimPendingKey = txt.at(0);
        return true;
    }

    const bool shifted = (mods & Qt::ShiftModifier) != 0;

    // Insert transitions
    if (key == Qt::Key_I && !shifted) {
        setVimMode(VimMode::Insert);
        return true;
    }
    if (key == Qt::Key_A && !shifted) {
        QTextCursor cur = textCursor();
        if (!cur.atBlockEnd()) {
            cur.movePosition(QTextCursor::Right);
            setTextCursor(cur);
        }
        setVimMode(VimMode::Insert);
        return true;
    }
    if ((key == Qt::Key_I && shifted) || txt == QStringLiteral("I")) {
        QTextCursor cur = textCursor();
        cur.movePosition(QTextCursor::StartOfBlock);
        const QString line = cur.block().text();
        int idx = 0;
        while (idx < line.size() && line.at(idx).isSpace())
            ++idx;
        cur.setPosition(cur.block().position() + idx);
        setTextCursor(cur);
        setVimMode(VimMode::Insert);
        return true;
    }
    if ((key == Qt::Key_A && shifted) || txt == QStringLiteral("A")) {
        QTextCursor cur = textCursor();
        cur.movePosition(QTextCursor::EndOfBlock);
        setTextCursor(cur);
        setVimMode(VimMode::Insert);
        return true;
    }
    if (key == Qt::Key_O && !shifted) {
        QTextCursor cur = textCursor();
        cur.movePosition(QTextCursor::EndOfBlock);
        cur.insertText(QStringLiteral("\n"));
        setTextCursor(cur);
        setVimMode(VimMode::Insert);
        return true;
    }
    if ((key == Qt::Key_O && shifted) || txt == QStringLiteral("O")) {
        QTextCursor cur = textCursor();
        cur.movePosition(QTextCursor::StartOfBlock);
        int pos = cur.position();
        cur.insertText(QStringLiteral("\n"));
        cur.setPosition(pos);
        setTextCursor(cur);
        setVimMode(VimMode::Insert);
        return true;
    }

    // Single-key edits & undo/paste
    if (txt == QStringLiteral("x")) {
        QTextCursor cur = textCursor();
        if (!cur.atBlockEnd()) {
            cur.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor);
            m_vimRegister = cur.selectedText();
            m_vimRegisterLinewise = false;
            cur.removeSelectedText();
            setTextCursor(cur);
        }
        return true;
    }
    if (key == Qt::Key_P && !shifted) {
        vimPaste(false);
        return true;
    }
    if ((key == Qt::Key_P && shifted) || txt == QStringLiteral("P")) {
        vimPaste(true);
        return true;
    }
    if (txt == QStringLiteral("u")) {
        undo();
        return true;
    }

    // Visual transitions
    if (key == Qt::Key_V && !shifted) {
        m_vimVisualAnchor = textCursor().position();
        setVimMode(VimMode::Visual);
        return true;
    }
    if ((key == Qt::Key_V && shifted) || txt == QStringLiteral("V")) {
        m_vimVisualAnchor = textCursor().position();
        setVimMode(VimMode::VisualLine);
        updateVisualSelection(m_vimVisualAnchor);
        return true;
    }

    // Search
    if (txt == QStringLiteral("/")) {
        emit vimSearchRequested();
        return true;
    }
    if (key == Qt::Key_N && !shifted) {
        emit vimSearchNextRequested();
        return true;
    }
    if ((key == Qt::Key_N && shifted) || txt == QStringLiteral("N")) {
        emit vimSearchPrevRequested();
        return true;
    }

    // Swallow printable characters in Normal mode so they don't edit text
    if (!txt.isEmpty() || key == Qt::Key_Backspace || key == Qt::Key_Delete ||
        key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Tab) {
        return true;
    }

    return false;
}
