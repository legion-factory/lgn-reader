#include <gtest/gtest.h>
#include <QApplication>
#include <QSignalSpy>
#include <QTest>
#include <QTextCursor>
#include "Editor.h"
#include "Preferences.h"

// Requires QApplication for widget tests
static int argc = 1;
static char *argv[] = {(char *)"test_editor"};

class EditorTest : public ::testing::Test {
protected:
    void SetUp() override {
        prefs = new Preferences();
        editor = new Editor(prefs);
        editor->show();
    }
    void TearDown() override {
        delete editor;
        delete prefs;
    }
    Preferences *prefs;
    Editor *editor;

    void typeText(const QString &text) {
        for (const QChar &ch : text) {
            QTest::keyClick(editor, ch.toLatin1());
        }
    }

    void setCursorPosition(int pos) {
        QTextCursor cur = editor->textCursor();
        cur.setPosition(pos);
        editor->setTextCursor(cur);
    }
};

// ---------------------------------------------------------------------------
// Basic operations
// ---------------------------------------------------------------------------
TEST_F(EditorTest, InitiallyEmpty) {
    EXPECT_TRUE(editor->toPlainText().isEmpty());
}

TEST_F(EditorTest, SetText) {
    editor->setPlainText("Hello world");
    EXPECT_EQ(editor->toPlainText(), "Hello world");
}

// ---------------------------------------------------------------------------
// Word count
// ---------------------------------------------------------------------------
TEST_F(EditorTest, WordCountEmpty) {
    EXPECT_EQ(editor->wordCount(), 0);
}

TEST_F(EditorTest, WordCountSingleWord) {
    editor->setPlainText("hello");
    EXPECT_EQ(editor->wordCount(), 1);
}

TEST_F(EditorTest, WordCountMultipleWords) {
    editor->setPlainText("one two three four");
    EXPECT_EQ(editor->wordCount(), 4);
}

TEST_F(EditorTest, WordCountMultipleLines) {
    editor->setPlainText("first line\nsecond line\nthird");
    EXPECT_EQ(editor->wordCount(), 5);
}

TEST_F(EditorTest, CharCount) {
    editor->setPlainText("Hello");
    EXPECT_EQ(editor->charCount(), 5);
}

TEST_F(EditorTest, CharCountWithSpaces) {
    editor->setPlainText("a b c");
    EXPECT_EQ(editor->charCount(), 5);
}

// ---------------------------------------------------------------------------
// Toggle bold/italic
// ---------------------------------------------------------------------------
TEST_F(EditorTest, ToggleBoldNoSelection) {
    editor->setPlainText("");
    editor->toggleBold();
    EXPECT_EQ(editor->toPlainText(), "****");
}

TEST_F(EditorTest, ToggleItalicNoSelection) {
    editor->setPlainText("");
    editor->toggleItalic();
    EXPECT_EQ(editor->toPlainText(), "**");
}

TEST_F(EditorTest, ToggleBoldWithSelection) {
    editor->setPlainText("hello");
    QTextCursor cur = editor->textCursor();
    cur.select(QTextCursor::Document);
    editor->setTextCursor(cur);
    editor->toggleBold();
    EXPECT_EQ(editor->toPlainText(), "**hello**");
}

TEST_F(EditorTest, ToggleItalicWithSelection) {
    editor->setPlainText("hello");
    QTextCursor cur = editor->textCursor();
    cur.select(QTextCursor::Document);
    editor->setTextCursor(cur);
    editor->toggleItalic();
    EXPECT_EQ(editor->toPlainText(), "*hello*");
}

// ---------------------------------------------------------------------------
// Bracket auto-completion
// ---------------------------------------------------------------------------
TEST_F(EditorTest, AutoCloseParen) {
    prefs->setEditorCompleteMatchingCharacters(true);
    editor->setPlainText("");
    QTest::keyClick(editor, '(');
    EXPECT_EQ(editor->toPlainText(), "()");
}

TEST_F(EditorTest, AutoCloseBracket) {
    prefs->setEditorCompleteMatchingCharacters(true);
    editor->setPlainText("");
    QTest::keyClick(editor, '[');
    EXPECT_EQ(editor->toPlainText(), "[]");
}

TEST_F(EditorTest, AutoCloseBrace) {
    prefs->setEditorCompleteMatchingCharacters(true);
    editor->setPlainText("");
    QTest::keyClick(editor, '{');
    EXPECT_EQ(editor->toPlainText(), "{}");
}

TEST_F(EditorTest, AutoCloseQuote) {
    prefs->setEditorCompleteMatchingCharacters(true);
    editor->setPlainText("");
    QTest::keyClick(editor, '"');
    EXPECT_EQ(editor->toPlainText(), "\"\"");
}

TEST_F(EditorTest, AutoCloseBacktick) {
    prefs->setEditorCompleteMatchingCharacters(true);
    editor->setPlainText("");
    QTest::keyClick(editor, '`');
    EXPECT_EQ(editor->toPlainText(), "``");
}

TEST_F(EditorTest, SkipOverClosingParen) {
    prefs->setEditorCompleteMatchingCharacters(true);
    editor->setPlainText("");
    QTest::keyClick(editor, '(');
    // Cursor is between ( and )
    QTest::keyClick(editor, ')');
    // Should skip over the ), not insert another
    EXPECT_EQ(editor->toPlainText(), "()");
}

TEST_F(EditorTest, NoAutoCloseWhenDisabled) {
    prefs->setEditorCompleteMatchingCharacters(false);
    editor->setPlainText("");
    QTest::keyClick(editor, '(');
    EXPECT_EQ(editor->toPlainText(), "(");
}

// ---------------------------------------------------------------------------
// Tab handling
// ---------------------------------------------------------------------------
TEST_F(EditorTest, TabInsertsSpaces) {
    prefs->setEditorConvertTabs(true);
    editor->setPlainText("");
    QTest::keyClick(editor, Qt::Key_Tab);
    EXPECT_EQ(editor->toPlainText(), "    ");
}

TEST_F(EditorTest, TabInsertsTab) {
    prefs->setEditorConvertTabs(false);
    editor->setPlainText("");
    QTest::keyClick(editor, Qt::Key_Tab);
    EXPECT_EQ(editor->toPlainText(), "\t");
}

// ---------------------------------------------------------------------------
// List continuation
// ---------------------------------------------------------------------------
TEST_F(EditorTest, UnorderedListContinuation) {
    editor->setPlainText("- item one");
    QTextCursor cur = editor->textCursor();
    cur.movePosition(QTextCursor::End);
    editor->setTextCursor(cur);
    QTest::keyClick(editor, Qt::Key_Return);
    EXPECT_TRUE(editor->toPlainText().contains("- item one\n- "));
}

TEST_F(EditorTest, OrderedListContinuation) {
    prefs->setEditorAutoIncrementNumberedLists(true);
    editor->setPlainText("1. item one");
    QTextCursor cur = editor->textCursor();
    cur.movePosition(QTextCursor::End);
    editor->setTextCursor(cur);
    QTest::keyClick(editor, Qt::Key_Return);
    EXPECT_TRUE(editor->toPlainText().contains("2. "));
}

TEST_F(EditorTest, EmptyListItemRemovesBullet) {
    editor->setPlainText("- ");
    QTextCursor cur = editor->textCursor();
    cur.movePosition(QTextCursor::End);
    editor->setTextCursor(cur);
    QTest::keyClick(editor, Qt::Key_Return);
    // Should remove the bullet and leave a blank line
    EXPECT_FALSE(editor->toPlainText().contains("- "));
}

// ---------------------------------------------------------------------------
// Word count signal
// ---------------------------------------------------------------------------
TEST_F(EditorTest, WordCountSignalEmitted) {
    QSignalSpy spy(editor, &Editor::wordCountChanged);
    editor->setPlainText("hello world");
    // Wait for the debounced timer
    QTest::qWait(500);
    EXPECT_GE(spy.count(), 1);
    auto args = spy.last();
    EXPECT_EQ(args.at(0).toInt(), 2); // 2 words
    EXPECT_EQ(args.at(1).toInt(), 11); // 11 chars
}


// ---------------------------------------------------------------------------
// Vim-lite mode tests
// ---------------------------------------------------------------------------
TEST_F(EditorTest, VimModeEnableDisableAndTransitions) {
    EXPECT_EQ(editor->vimMode(), Editor::VimMode::Disabled);
    EXPECT_TRUE(editor->vimModeLabel().isEmpty());

    QSignalSpy spy(editor, &Editor::vimModeChanged);
    prefs->setEditorVimMode(true);
    editor->applyPreferences();
    EXPECT_EQ(editor->vimMode(), Editor::VimMode::Normal);
    EXPECT_EQ(editor->vimModeLabel(), "-- NORMAL --");
    EXPECT_GE(editor->cursorWidth(), 8);

    // i -> Insert mode (thin cursor)
    QTest::keyClick(editor, Qt::Key_I);
    EXPECT_EQ(editor->vimMode(), Editor::VimMode::Insert);
    EXPECT_EQ(editor->vimModeLabel(), "-- INSERT --");
    EXPECT_EQ(editor->cursorWidth(), 1);

    // Typing works in Insert mode
    typeText("hello");
    EXPECT_EQ(editor->toPlainText(), "hello");

    // Esc -> back to Normal mode (block cursor)
    QTest::keyClick(editor, Qt::Key_Escape);
    EXPECT_EQ(editor->vimMode(), Editor::VimMode::Normal);
    EXPECT_GE(editor->cursorWidth(), 8);

    // v -> Visual, Esc -> Normal
    QTest::keyClick(editor, Qt::Key_V);
    EXPECT_EQ(editor->vimMode(), Editor::VimMode::Visual);
    EXPECT_EQ(editor->vimModeLabel(), "-- VISUAL --");
    QTest::keyClick(editor, Qt::Key_Escape);
    EXPECT_EQ(editor->vimMode(), Editor::VimMode::Normal);

    // V -> VisualLine, Esc -> Normal
    QTest::keyClick(editor, Qt::Key_V, Qt::ShiftModifier);
    EXPECT_EQ(editor->vimMode(), Editor::VimMode::VisualLine);
    EXPECT_EQ(editor->vimModeLabel(), "-- VISUAL LINE --");
    QTest::keyClick(editor, Qt::Key_Escape);
    EXPECT_EQ(editor->vimMode(), Editor::VimMode::Normal);

    // Disable restores Disabled state and thin cursor
    prefs->setEditorVimMode(false);
    editor->applyPreferences();
    EXPECT_EQ(editor->vimMode(), Editor::VimMode::Disabled);
    EXPECT_EQ(editor->cursorWidth(), 1);
    EXPECT_GE(spy.count(), 5);
}

TEST_F(EditorTest, VimMotionsBasicAndLine) {
    prefs->setEditorVimMode(true);
    editor->applyPreferences();
    editor->setPlainText("  alpha beta\nsecond line\nthird line");
    setCursorPosition(0);

    // ^ jumps to first non-whitespace ('a' at index 2)
    QTest::keyClick(editor, Qt::Key_AsciiCircum, Qt::ShiftModifier);
    EXPECT_EQ(editor->textCursor().position(), 2);

    // l moves right, h moves left
    QTest::keyClick(editor, Qt::Key_L);
    EXPECT_EQ(editor->textCursor().position(), 3);
    QTest::keyClick(editor, Qt::Key_H);
    EXPECT_EQ(editor->textCursor().position(), 2);

    // $ moves to end of first line, 0 moves to start
    QTest::keyClick(editor, Qt::Key_Dollar, Qt::ShiftModifier);
    EXPECT_EQ(editor->textCursor().position(), 12);
    QTest::keyClick(editor, Qt::Key_0);
    EXPECT_EQ(editor->textCursor().position(), 0);

    // j moves down, k moves up
    QTest::keyClick(editor, Qt::Key_J);
    EXPECT_EQ(editor->textCursor().blockNumber(), 1);
    QTest::keyClick(editor, Qt::Key_K);
    EXPECT_EQ(editor->textCursor().blockNumber(), 0);

    // G moves to last line, gg moves to start
    QTest::keyClick(editor, Qt::Key_G, Qt::ShiftModifier);
    EXPECT_EQ(editor->textCursor().blockNumber(), 2);
    QTest::keyClick(editor, Qt::Key_G);
    QTest::keyClick(editor, Qt::Key_G);
    EXPECT_EQ(editor->textCursor().position(), 0);
}

TEST_F(EditorTest, VimDeleteYankPasteUndoRedo) {
    prefs->setEditorVimMode(true);
    editor->applyPreferences();
    editor->setPlainText("line1\nline2\nline3");
    setCursorPosition(0);

    // dd deletes line1 and yanks it
    QTest::keyClick(editor, Qt::Key_D);
    QTest::keyClick(editor, Qt::Key_D);
    EXPECT_EQ(editor->toPlainText(), "line2\nline3");

    // p pastes line1 below current line (line2)
    QTest::keyClick(editor, Qt::Key_P);
    EXPECT_EQ(editor->toPlainText(), "line2\nline1\nline3");

    // u undoes paste
    QTest::keyClick(editor, Qt::Key_U);
    EXPECT_EQ(editor->toPlainText(), "line2\nline3");

    // Ctrl+R redoes paste
    QTest::keyClick(editor, Qt::Key_R, Qt::ControlModifier);
    EXPECT_EQ(editor->toPlainText(), "line2\nline1\nline3");

    // yy yanks current line (line1) and P pastes it above
    QTest::keyClick(editor, Qt::Key_Y);
    QTest::keyClick(editor, Qt::Key_Y);
    QTest::keyClick(editor, Qt::Key_P, Qt::ShiftModifier);
    EXPECT_EQ(editor->toPlainText(), "line2\nline1\nline1\nline3");
}

TEST_F(EditorTest, VimVisualDeleteAndSearchSignals) {
    prefs->setEditorVimMode(true);
    editor->applyPreferences();
    editor->setPlainText("abcdef");
    setCursorPosition(1); // 'b'

    // v + l + l + d deletes "bc"
    QTest::keyClick(editor, Qt::Key_V);
    QTest::keyClick(editor, Qt::Key_L);
    QTest::keyClick(editor, Qt::Key_L);
    QTest::keyClick(editor, Qt::Key_D);
    EXPECT_EQ(editor->vimMode(), Editor::VimMode::Normal);
    EXPECT_EQ(editor->toPlainText(), "adef");

    // Search signals: /, n, N
    QSignalSpy spySearch(editor, &Editor::vimSearchRequested);
    QSignalSpy spyNext(editor, &Editor::vimSearchNextRequested);
    QSignalSpy spyPrev(editor, &Editor::vimSearchPrevRequested);
    QTest::keyClick(editor, Qt::Key_Slash);
    QTest::keyClick(editor, Qt::Key_N);
    QTest::keyClick(editor, Qt::Key_N, Qt::ShiftModifier);
    EXPECT_EQ(spySearch.count(), 1);
    EXPECT_EQ(spyNext.count(), 1);
    EXPECT_EQ(spyPrev.count(), 1);
}

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
