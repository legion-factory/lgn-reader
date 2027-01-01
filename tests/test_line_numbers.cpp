#include <gtest/gtest.h>
#include <QApplication>
#include <QImage>
#include <QPainter>
#include <QPixmap>
#include <QScrollBar>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTextCursor>

#include "Editor.h"
#include "MainWindow.h"
#include "Preferences.h"

namespace {

QWidget *gutterOf(Editor *editor)
{
    const auto widgets = editor->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly);
    for (QWidget *w : widgets) {
        if (w != editor->viewport() && w->y() == 0
            && w->height() == editor->height()
            && w->width() == editor->lineNumberAreaWidth())
            return w;
    }
    return nullptr;
}

// Verify painted numbers against cursor positions, independently of the block
// geometry used by the gutter.
void expectAligned(Editor *editor)
{
    QApplication::processEvents();
    QWidget *gutter = gutterOf(editor);
    ASSERT_NE(gutter, nullptr);
    ASSERT_TRUE(gutter->isVisible());

    const QImage actual = gutter->grab().toImage().convertToFormat(QImage::Format_ARGB32);
    ASSERT_FALSE(actual.isNull());

    const EditorTheme &theme = editor->currentTheme();
    const bool dark = theme.background.lightnessF() < 0.5;
    const QColor bg = dark ? theme.background.lighter(112) : theme.background.darker(104);
    QColor normal = theme.foreground;
    normal.setAlpha(dark ? 200 : 190);
    const QColor current = dark ? theme.foreground.lighter(130) : theme.foreground.darker(140);

    QImage expected(actual.size(), QImage::Format_ARGB32);
    expected.setDevicePixelRatio(actual.devicePixelRatio());
    expected.fill(bg);

    const int viewportTop = editor->viewport()->y() - gutter->y();
    QPainter painter(&expected);
    painter.setClipRect(QRect(0, viewportTop, gutter->width(), editor->viewport()->height()));
    painter.setFont(editor->font());
    int drawn = 0;
    for (QTextBlock block = editor->cursorForPosition(QPoint(0, 0)).block();
         block.isValid(); block = block.next()) {
        if (!block.isVisible())
            continue;
        const int top = editor->cursorRect(QTextCursor(block)).top();
        if (top > editor->viewport()->height())
            break;
        painter.setPen(block == editor->textCursor().block() ? current : normal);
        painter.drawText(0, viewportTop + top, gutter->width() - 6,
                         editor->fontMetrics().height(),
                         Qt::AlignRight | Qt::AlignVCenter,
                         QString::number(block.blockNumber() + 1));
        ++drawn;
    }
    painter.end();

    EXPECT_GT(drawn, 0);
    int different = 0;
    int firstDiff = -1;
    for (int y = 0; y < actual.height(); ++y) {
        for (int x = 0; x < actual.width(); ++x) {
            const QColor a = actual.pixelColor(x, y);
            const QColor e = expected.pixelColor(x, y);
            if (qAbs(a.red() - e.red()) + qAbs(a.green() - e.green())
                + qAbs(a.blue() - e.blue()) > 30) {
                ++different;
                if (firstDiff < 0)
                    firstDiff = y;
            }
        }
    }
    if (different > 0) {
        const QString dir = qEnvironmentVariable("LGNREADER_TEST_IMAGE_DIR");
        if (!dir.isEmpty()) {
            static int n = 0;
            actual.save(dir + QString("/actual-%1.png").arg(n));
            expected.save(dir + QString("/expected-%1.png").arg(n));
            editor->grab().save(dir + QString("/editor-%1.png").arg(n));
            ++n;
        }
    }
    EXPECT_EQ(different, 0) << "Gutter differs from text layout; first different pixel row: " << firstDiff;
    EXPECT_NEAR(gutter->geometry().right() + 1, editor->viewport()->x(), editor->frameWidth());
}

void enlargeBlock(Editor *editor, int number, int points)
{
    const QTextBlock block = editor->document()->findBlockByNumber(number);
    QTextCursor cursor(editor->document());
    cursor.setPosition(block.position());
    cursor.setPosition(block.position() + block.length() - 1, QTextCursor::KeepAnchor);
    QTextCharFormat format;
    format.setFontPointSize(points);
    cursor.mergeCharFormat(format);
}

} // namespace

class LineNumbersTest : public ::testing::Test {
protected:
    void SetUp() override {
        ASSERT_TRUE(tempDir.isValid());
        prefs = new Preferences(tempDir.path());
        prefs->setEditorStyleName("Solarized (Dark)");
        prefs->setEditorLineSpacing(9.0);
        prefs->setEditorVerticalInset(37);
        editor = new Editor(prefs);
        editor->resize(900, 450);
        editor->show();
        editor->setPlainText("# Hello World!\n\n\nWtf with my line nubver ?");
        editor->setVimEnabled(true);
        QApplication::processEvents();
    }
    void TearDown() override {
        delete editor;
        delete prefs;
    }
    void setLongDocument() {
        QStringList lines;
        for (int i = 0; i < 80; ++i) {
            if (i % 5 == 0)
                lines << QString("wrapping text ").repeated(25);
            else if (i % 4 == 0)
                lines << QString();
            else
                lines << QString("line %1").arg(i + 1);
        }
        editor->setPlainText(lines.join('\n'));
    }
    QTemporaryDir tempDir;
    Preferences *prefs = nullptr;
    Editor *editor = nullptr;
};

TEST_F(LineNumbersTest, AlignsWithInsetSpacingAndDocumentMargin) {
    expectAligned(editor);
    editor->document()->setDocumentMargin(17);
    expectAligned(editor);

    enlargeBlock(editor, 0, 30);
    QApplication::processEvents();
    const int line1 = editor->cursorRect(QTextCursor(editor->document()->findBlockByNumber(0))).top();
    const int following = editor->cursorRect(QTextCursor(editor->document()->findBlockByNumber(1))).top();
    EXPECT_GT(following - line1, editor->fontMetrics().height());
    expectAligned(editor);

    for (int inset : {0, 12, 65}) {
        prefs->setEditorVerticalInset(inset);
        prefs->setEditorLineSpacing(inset == 0 ? 0.0 : 4.5);
        editor->applyPreferences();
        expectAligned(editor);
    }
}

TEST_F(LineNumbersTest, FollowsFontSizeWidthLimitAndCurrentLine) {
    setLongDocument();
    editor->setPlainText(editor->toPlainText().left(700));
    for (int size : {10, 14, 22}) {
        QFont font = prefs->editorFont();
        font.setPointSize(size);
        prefs->setEditorFont(font);
        editor->applyPreferences();
        QTextCursor cursor(editor->document()->findBlockByNumber(2));
        editor->setTextCursor(cursor);
        editor->verticalScrollBar()->setValue(0);
        expectAligned(editor);

        prefs->setEditorWidthLimited(true);
        prefs->setEditorMaximumWidth(350);
        editor->applyPreferences();
        editor->verticalScrollBar()->setValue(0);
        EXPECT_GT(editor->textColumnLeft(), editor->lineNumberAreaWidth());
        expectAligned(editor);
    }

    prefs->setEditorShowLineNumbers(false);
    editor->applyPreferences();
    EXPECT_EQ(editor->lineNumberAreaWidth(), 0);
    prefs->setEditorShowLineNumbers(true);
    editor->applyPreferences();
    editor->verticalScrollBar()->setValue(0);
    expectAligned(editor);
}

TEST_F(LineNumbersTest, AlignsWhenScrolledThroughWrappedBlocks) {
    setLongDocument();
    ASSERT_GT(editor->document()->firstBlock().layout()->lineCount(), 1);
    QScrollBar *sb = editor->verticalScrollBar();
    ASSERT_GT(sb->maximum(), 20);
    for (int value : {1, 2, 5, 11, 20, sb->maximum()}) {
        SCOPED_TRACE(value);
        sb->setValue(value);
        expectAligned(editor);
    }
    sb->setValue(0);
    expectAligned(editor);
}

TEST_F(LineNumbersTest, AlignsInMinimalMode) {
    const bool hadEnv = qEnvironmentVariableIsSet("LGNREADER_CONFIG_DIR");
    const QByteArray oldEnv = qgetenv("LGNREADER_CONFIG_DIR");
    prefs->setGeneralShowWelcome(false);
    prefs->sync();
    qputenv("LGNREADER_CONFIG_DIR", tempDir.path().toUtf8());
    {
        MainWindow window;
        window.resize(1000, 600);
        window.show();
        Editor *ed = window.findChild<Editor *>();
        ASSERT_NE(ed, nullptr);
        ed->setPlainText("first\n\nthird\nfourth");
        for (bool minimal : {false, true, false}) {
            window.setMinimalUi(minimal);
            expectAligned(ed);
        }
        ed->document()->setModified(false);
    }
    if (hadEnv)
        qputenv("LGNREADER_CONFIG_DIR", oldEnv);
    else
        qunsetenv("LGNREADER_CONFIG_DIR");
}

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    Q_INIT_RESOURCE(windown3000);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
