#pragma once

#include <QPlainTextEdit>
#include "MarkdownHighlighter.h"

class Preferences;

/// Markdown editor widget with syntax highlighting, auto-completion,
/// bracket pairing, smart list continuation, and optional Vim-lite mode.
class Editor : public QPlainTextEdit
{
    Q_OBJECT

public:
    enum class VimMode {
        Disabled,
        Normal,
        Insert,
        Visual,
        VisualLine
    };
    Q_ENUM(VimMode)

    explicit Editor(Preferences *prefs, QWidget *parent = nullptr);

    void applyTheme(const EditorTheme &theme);
    void applyPreferences();
    int wordCount() const;
    int charCount() const;

    MarkdownHighlighter *highlighter() const { return m_highlighter; }
    const EditorTheme &currentTheme() const { return m_currentTheme; }

    // Vim-lite mode API
    VimMode vimMode() const { return m_vimMode; }
    void setVimEnabled(bool enabled);
    QString vimModeLabel() const;

    // Public formatting actions (called from MainWindow menus/toolbar)
    void toggleBold();
    void toggleItalic();
    void indentSelection();
    void unindentSelection();

signals:
    void wordCountChanged(int words, int chars);
    void vimModeChanged(Editor::VimMode mode);
    void vimSearchRequested();
    void vimSearchNextRequested();
    void vimSearchPrevRequested();

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void insertFromMimeData(const QMimeData *source) override;

private:
    bool handleVimKeyPress(QKeyEvent *event);
    bool applyVimMotion(QKeyEvent *event, QTextCursor &cur, QTextCursor::MoveMode moveMode);
    void setVimMode(VimMode mode);
    void updateVimCursorWidth();
    void updateVisualSelection(int targetPos);
    void vimDeleteCurrentLine();
    void vimYankCurrentLine();
    void vimPaste(bool before);
    int visibleLineCount() const;

    void handleReturn();
    void handleTab(bool shift);
    void handleBackspace();
    void insertMatchingChar(QChar opening, QChar closing);
    void updateWordCount();
    void toggleWrap(const QString &before, const QString &after);
    void wrapSelection(const QString &before, const QString &after);

    MarkdownHighlighter *m_highlighter;
    Preferences *m_prefs;
    QTimer *m_wordCountTimer;
    EditorTheme m_currentTheme;

    // Vim-lite state
    VimMode m_vimMode = VimMode::Disabled;
    QChar m_vimPendingKey;
    QString m_vimRegister;
    bool m_vimRegisterLinewise = false;
    int m_vimVisualAnchor = 0;
};
