#include <gtest/gtest.h>
#include <QApplication>
#include <QSignalSpy>
#include <QTemporaryDir>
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
        ASSERT_TRUE(tempDir.isValid());
        prefs = new Preferences(tempDir.path());
        editor = new Editor(prefs);
        editor->show();
    }
    void TearDown() override {
        delete editor;
        delete prefs;
    }
    QTemporaryDir tempDir;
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
// FakeVim mode integration tests
// ---------------------------------------------------------------------------
#include <fakevim/fakevimhandler.h>

TEST_F(EditorTest, VimOffPassesKeysThroughNormally) {
    prefs->setEditorVimMode(false);
    editor->applyPreferences();
    EXPECT_FALSE(editor->isVimEnabled());
    EXPECT_EQ(editor->fakeVimHandler(), nullptr);

    editor->setPlainText("hello world");
    setCursorPosition(0);
    // Typing 'cw' with Vim OFF must insert literal "cw", not change word
    QTest::keyClick(editor, Qt::Key_C);
    QTest::keyClick(editor, Qt::Key_W);
    EXPECT_EQ(editor->toPlainText(), "cwhello world");
}

TEST_F(EditorTest, FakeVimChangeWordAndRepeat) {
    prefs->setEditorVimMode(true);
    editor->applyPreferences();
    ASSERT_TRUE(editor->isVimEnabled());
    ASSERT_NE(editor->fakeVimHandler(), nullptr);

    editor->setPlainText("alpha beta gamma");
    setCursorPosition(0);

    // cw replaces "alpha" and enters insert mode
    editor->fakeVimHandler()->handleInput("cwONE<Esc>");
    EXPECT_EQ(editor->toPlainText(), "ONE beta gamma");

    // Move to next word ("beta") and repeat with '.'
    editor->fakeVimHandler()->handleInput("w.");
    EXPECT_EQ(editor->toPlainText(), "ONE ONE gamma");

    // Undo with 'u' restores "beta"
    editor->fakeVimHandler()->handleInput("u");
    EXPECT_EQ(editor->toPlainText(), "ONE beta gamma");
}

TEST_F(EditorTest, FakeVimTextObjectsAndDeleteCounts) {
    prefs->setEditorVimMode(true);
    editor->applyPreferences();
    ASSERT_TRUE(editor->isVimEnabled());

    // ciw replaces inner word when cursor is in the middle of a word
    editor->setPlainText("hello world again");
    setCursorPosition(8); // inside "world"
    editor->fakeVimHandler()->handleInput("ciwLGN<Esc>");
    EXPECT_EQ(editor->toPlainText(), "hello LGN again");

    // dw deletes one word; 2dw deletes two words
    editor->setPlainText("one two three four");
    setCursorPosition(0);
    editor->fakeVimHandler()->handleInput("dw");
    EXPECT_EQ(editor->toPlainText(), "two three four");

    editor->fakeVimHandler()->handleInput("2dw");
    EXPECT_EQ(editor->toPlainText(), "four");
}

TEST_F(EditorTest, FakeVimCountedMotionsAndLineJump) {
    prefs->setEditorVimMode(true);
    editor->applyPreferences();
    ASSERT_TRUE(editor->isVimEnabled());

    editor->setPlainText("line1\nline2\nline3\nline4\nline5");
    setCursorPosition(0);

    // 3j moves down 3 lines to line4 (0-based block 3)
    editor->fakeVimHandler()->handleInput("3j");
    EXPECT_EQ(editor->textCursor().blockNumber(), 3);

    // :2<CR> jumps to line 2 (0-based block 1)
    editor->fakeVimHandler()->handleInput(":2<CR>");
    EXPECT_EQ(editor->textCursor().blockNumber(), 1);
}

TEST_F(EditorTest, FakeVimExCommandsEmitSignals) {
    prefs->setEditorVimMode(true);
    editor->applyPreferences();
    ASSERT_TRUE(editor->isVimEnabled());

    QSignalSpy spySave(editor, &Editor::vimSaveRequested);
    QSignalSpy spyClose(editor, &Editor::vimCloseRequested);
    QSignalSpy spySaveClose(editor, &Editor::vimSaveAndCloseRequested);

    editor->fakeVimHandler()->handleInput(":w<CR>");
    EXPECT_EQ(spySave.count(), 1);

    editor->fakeVimHandler()->handleInput(":q<CR>");
    ASSERT_EQ(spyClose.count(), 1);
    EXPECT_FALSE(spyClose.takeFirst().at(0).toBool());

    editor->fakeVimHandler()->handleInput(":q!<CR>");
    ASSERT_EQ(spyClose.count(), 1);
    EXPECT_TRUE(spyClose.takeFirst().at(0).toBool());

    editor->fakeVimHandler()->handleInput(":wq<CR>");
    EXPECT_EQ(spySaveClose.count(), 1);
}

TEST_F(EditorTest, FormatTableAtCursorAlignsMarkdown) {
    editor->setPlainText("| A | BB |\n|---|---|\n| 1 | 2 |\n");
    QTextCursor cur = editor->textCursor();
    cur.movePosition(QTextCursor::Start);
    editor->setTextCursor(cur);
    editor->formatTableAtCursor();
    const QStringList lines = editor->toPlainText().split('\n');
    ASSERT_GE(lines.size(), 3);
    EXPECT_EQ(lines.at(0).size(), lines.at(1).size());
    EXPECT_EQ(lines.at(0).size(), lines.at(2).size());
}

TEST_F(EditorTest, FakeVimToggleOffRestoresNormalEditing) {
    prefs->setEditorVimMode(true);
    editor->applyPreferences();
    EXPECT_TRUE(editor->isVimEnabled());

    prefs->setEditorVimMode(false);
    editor->applyPreferences();
    EXPECT_FALSE(editor->isVimEnabled());

    editor->setPlainText("abc");
    setCursorPosition(0);
    QTest::keyClick(editor, Qt::Key_D);
    QTest::keyClick(editor, Qt::Key_W);
    EXPECT_EQ(editor->toPlainText(), "dwabc");
}

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
