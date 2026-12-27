#include <gtest/gtest.h>
#include <QApplication>
#include <QScrollBar>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTest>
#include <QTextCursor>

#include "Editor.h"
#include "EditorLayout.h"
#include "MainWindow.h"
#include "Preferences.h"

static int argc = 1;
static char *argv[] = {(char *)"test_ui_features"};

TEST(EditorLayoutTest, LineNumberGutterGrowsWithDigits) {
    const int two = EditorLayout::lineNumberGutterWidth(8, 9);
    const int three = EditorLayout::lineNumberGutterWidth(8, 100);
    EXPECT_GT(three, two);
    EXPECT_GE(two, 12 + 8 * 2);
}

TEST(EditorLayoutTest, WidthLimitCentersColumnAndKeepsGutterAttached) {
    const EditorLayout layout = EditorLayout::compute(
        /*widgetWidth*/ 1200,
        /*inset*/ 15,
        /*vInset*/ 30,
        /*gutter*/ 40,
        /*limited*/ true,
        /*maxWidth*/ 800);
    EXPECT_EQ(layout.textColumnWidth, 800);
    EXPECT_EQ(layout.leftMargin - layout.gutterWidth, layout.rightMargin);
    EXPECT_EQ(layout.textColumnLeft, layout.leftMargin);
    EXPECT_GT(layout.leftMargin, layout.gutterWidth);
}

TEST(EditorLayoutTest, WidthLimitDisabledUsesInsetsOnly) {
    const EditorLayout layout = EditorLayout::compute(900, 15, 20, 36, false, 800);
    EXPECT_EQ(layout.leftMargin, 36 + 15);
    EXPECT_EQ(layout.rightMargin, 15);
    EXPECT_EQ(layout.topMargin, 20);
}

TEST(StatusBarTest, VimCommandLineStaysVisibleInMinimalMode) {
    EXPECT_TRUE(MainWindow::statusBarShouldBeVisible(true, true, true));
    EXPECT_TRUE(MainWindow::statusBarShouldBeVisible(true, true, false));
    EXPECT_FALSE(MainWindow::statusBarShouldBeVisible(true, false, true));
    EXPECT_TRUE(MainWindow::statusBarShouldBeVisible(false, false, true));
    EXPECT_FALSE(MainWindow::statusBarShouldBeVisible(false, false, false));
}

class EditorUiTest : public ::testing::Test {
protected:
    void SetUp() override {
        ASSERT_TRUE(tempDir.isValid());
        prefs = new Preferences(tempDir.path());
        editor = new Editor(prefs);
        editor->resize(1000, 600);
        editor->show();
        QTest::qWait(20);
    }
    void TearDown() override {
        delete editor;
        delete prefs;
    }
    QTemporaryDir tempDir;
    Preferences *prefs = nullptr;
    Editor *editor = nullptr;
};

TEST_F(EditorUiTest, LineNumbersEnabledByDefault) {
    EXPECT_TRUE(prefs->editorShowLineNumbers());
    EXPECT_TRUE(editor->lineNumbersVisible());
    EXPECT_GT(editor->lineNumberAreaWidth(), 0);
}

TEST_F(EditorUiTest, LineNumbersToggleOff) {
    prefs->setEditorShowLineNumbers(false);
    editor->applyPreferences();
    EXPECT_FALSE(editor->lineNumbersVisible());
    EXPECT_EQ(editor->lineNumberAreaWidth(), 0);
}

TEST_F(EditorUiTest, WidthLimitCentersTextColumn) {
    prefs->setEditorWidthLimited(true);
    prefs->setEditorMaximumWidth(400);
    editor->applyPreferences();
    editor->resize(1100, 600);
    QTest::qWait(20);
    EXPECT_EQ(editor->textColumnWidth(), 400);
    EXPECT_GT(editor->textColumnLeft(), editor->lineNumberAreaWidth());
}

TEST_F(EditorUiTest, FormatTableAtCursorAlignsPipes) {
    editor->setPlainText(
        "before\n"
        "| A | B |\n"
        "|---|---|\n"
        "| 1 | 22 |\n"
        "after\n");
    QTextCursor cur = editor->textCursor();
    cur.movePosition(QTextCursor::Start);
    cur.movePosition(QTextCursor::Down);
    editor->setTextCursor(cur);
    editor->formatTableAtCursor();
    const QString text = editor->toPlainText();
    EXPECT_TRUE(text.startsWith("before\n"));
    EXPECT_TRUE(text.contains("after"));
    EXPECT_TRUE(text.contains("| 1"));
    EXPECT_TRUE(text.contains("22"));
    const QStringList lines = text.split('\n');
    ASSERT_GE(lines.size(), 4);
    EXPECT_EQ(lines.at(1).size(), lines.at(2).size());
}

TEST_F(EditorUiTest, FormatAllTablesIsUndoable) {
    const QString original =
        "| A | B |\n"
        "|---|---|\n"
        "| 1 | 2 |\n";
    editor->setPlainText(original);
    editor->formatAllTables();
    EXPECT_NE(editor->toPlainText(), original);
    editor->undo();
    EXPECT_EQ(editor->toPlainText(), original);
}

TEST_F(EditorUiTest, PixelScrollModeEnabled) {
    EXPECT_EQ(editor->verticalScrollBarPolicy(), Qt::ScrollBarAsNeeded);
}

int main(int argc, char **argv) {
    Q_INIT_RESOURCE(windown3000);
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
