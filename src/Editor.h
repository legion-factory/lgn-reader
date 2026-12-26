#pragma once

#include <QPlainTextEdit>
#include <QTextEdit>
#include "MarkdownHighlighter.h"

class Preferences;

namespace FakeVim::Internal {
class FakeVimHandler;
struct ExCommand;
}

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
    const EditorTheme &currentTheme() const { return m_currentTheme; }

    // FakeVim mode API
    bool isVimEnabled() const { return m_fakeVim != nullptr; }
    void setVimEnabled(bool enabled);
    FakeVim::Internal::FakeVimHandler *fakeVimHandler() const { return m_fakeVim; }

    QString vimCommandBuffer() const { return m_vimCommandBuffer; }
    QString vimStatusData() const { return m_vimStatusData; }
    int vimMessageLevel() const { return m_vimMessageLevel; }
    QString vimStatusText() const;

    // Public formatting actions (called from MainWindow menus/toolbar)
    void toggleBold();
    void toggleItalic();
    void indentSelection();
    void unindentSelection();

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

    MarkdownHighlighter *m_highlighter;
    Preferences *m_prefs;
    QTimer *m_wordCountTimer;
    EditorTheme m_currentTheme;

    // FakeVim state (nullptr when Vim mode is OFF -> zero key interception)
    FakeVim::Internal::FakeVimHandler *m_fakeVim = nullptr;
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
