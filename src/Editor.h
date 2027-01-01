#pragma once

#include <QPlainTextEdit>
#include <QTextEdit>
#include "MarkdownHighlighter.h"

class Preferences;
class QPaintEvent;
class QResizeEvent;
class QWheelEvent;
class QContextMenuEvent;
class QPropertyAnimation;

namespace FakeVim::Internal {
class FakeVimHandler;
struct ExCommand;
}

class LineNumberArea;

/// Markdown editor widget with syntax highlighting, auto-completion,
/// bracket pairing, smart list continuation, and optional FakeVim mode.
class Editor : public QPlainTextEdit
{
    Q_OBJECT

public:
    explicit Editor(Preferences *prefs, QWidget *parent = nullptr);
    ~Editor() override;

    void applyTheme(const EditorTheme &theme);
    void applyPreferences();
    int wordCount() const;
    int charCount() const;

    MarkdownHighlighter *highlighter() const { return m_highlighter; }
    void setPlainTextMode(bool plain);
    bool isPlainTextMode() const { return m_plainTextMode; }
    const EditorTheme &currentTheme() const { return m_currentTheme; }

    // FakeVim mode API
    bool isVimEnabled() const { return m_fakeVim != nullptr; }
    void setVimEnabled(bool enabled);
    FakeVim::Internal::FakeVimHandler *fakeVimHandler() const { return m_fakeVim; }

    /// Paste plain text from the system clipboard in any mode (Normal: after cursor,
    /// Insert: at cursor, Visual: replace selection; non-Vim: standard paste).
    void pasteFromSystemClipboard();

    /// Shortcuts that bypass FakeVim in every mode (Save + system clipboard paste).
    QList<QKeySequence> vimBypassShortcuts() const;
    bool isVimBypassShortcut(const QKeyEvent *event) const;
    bool isVimSaveShortcut(const QKeyEvent *event) const;
    bool isVimPasteShortcut(const QKeyEvent *event) const;

    QString vimCommandBuffer() const { return m_vimCommandBuffer; }
    QString vimStatusData() const { return m_vimStatusData; }
    int vimMessageLevel() const { return m_vimMessageLevel; }
    QString vimStatusText() const;

    // Public formatting actions (called from MainWindow menus/toolbar)
    void toggleBold();
    void toggleItalic();
    void indentSelection();
    void unindentSelection();
    void formatTableAtCursor();
    void formatAllTables();

    // Layout / gutter (also used by unit tests)
    bool lineNumbersVisible() const { return m_lineNumbersVisible; }
    int lineNumberAreaWidth() const;
    int textColumnLeft() const { return m_textColumnLeft; }
    int textColumnWidth() const { return m_textColumnWidth; }
    void lineNumberAreaPaintEvent(QPaintEvent *event);

signals:
    void wordCountChanged(int words, int chars);
    void vimStatusChanged(const QString &statusText, const QString &statusData, int messageLevel);
    void vimExtraInformation(const QString &text);
    void vimSaveRequested();
    void vimCloseRequested(bool force);
    void vimSaveAndCloseRequested();

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void insertFromMimeData(const QMimeData *source) override;
    void resizeEvent(QResizeEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    void setupFakeVim();
    void teardownFakeVim();
    void updateVimExtraSelections();
    void highlightVimMatches(const QString &pattern);
    void handleVimBlockSelection(const QTextCursor &tc);
    void disableVimBlockSelection();
    void updateVimBlockSelection();
    void handleVimExCommand(bool *handled, const FakeVim::Internal::ExCommand &cmd);

    void handleReturn();
    void handleTab(bool shift);
    void handleBackspace();
    void insertMatchingChar(QChar opening, QChar closing);
    void updateWordCount();
    void toggleWrap(const QString &before, const QString &after);
    void wrapSelection(const QString &before, const QString &after);

    void updateEditorChrome();
    void updateLineNumberArea(const QRect &rect, int dy);
    void replaceDocumentTextPreservingUndo(const QString &text);
    void applyLineSpacing();

    MarkdownHighlighter *m_highlighter;
    Preferences *m_prefs;
    QTimer *m_wordCountTimer;
    EditorTheme m_currentTheme;

    LineNumberArea *m_lineNumberArea = nullptr;
    bool m_lineNumbersVisible = true;
    bool m_plainTextMode = false;
    int m_textColumnLeft = 0;
    int m_textColumnWidth = 0;
    qreal m_appliedLineSpacing = -1.0;
    QPropertyAnimation *m_scrollAnim = nullptr;

    // FakeVim state (nullptr when Vim mode is OFF -> zero key interception)
    FakeVim::Internal::FakeVimHandler *m_fakeVim = nullptr;
    QObject *m_vimBypassFilter = nullptr;
    QString m_vimCommandBuffer;
    QString m_vimStatusData;
    int m_vimMessageLevel = 0;
    bool m_vimInsertMode = false;
    bool m_vimHasBlockSelection = false;
    QList<QTextEdit::ExtraSelection> m_vimSearchSelections;
    QList<QTextEdit::ExtraSelection> m_vimBlockSelections;
    QList<QTextEdit::ExtraSelection> m_vimClearSelections;
    QList<QTextEdit::ExtraSelection> m_vimExtraSelections;
};
