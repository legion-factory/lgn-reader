#include <gtest/gtest.h>
#include <QApplication>
#include <QFile>
#include <QTextLayout>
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

int colorDistance(const QColor &a, const QColor &b)
{
    return qAbs(a.red() - b.red()) + qAbs(a.green() - b.green())
         + qAbs(a.blue() - b.blue());
}

struct PaintedLine {
    int number;
    int top;
    int end;
    bool full;
    bool current;
};

// Compare vertical ink distribution. Font rasterization can differ between
// widget pixmaps and images on Windows, while the position must remain the same.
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

    QPixmap expectedPixmap(actual.size());
    expectedPixmap.setDevicePixelRatio(actual.devicePixelRatio());
    expectedPixmap.fill(bg);

    const int viewportTop = editor->viewport()->y() - gutter->y();
    const int viewportEnd = viewportTop + editor->viewport()->height();
    const int fontHeight = editor->fontMetrics().height();

    QList<PaintedLine> lines;
    QPainter painter(&expectedPixmap);
    painter.setClipRect(QRect(0, viewportTop, gutter->width(), editor->viewport()->height()));
    painter.setFont(editor->font());

    for (QTextBlock block = editor->cursorForPosition(QPoint(0, 0)).block();
         block.isValid(); block = block.next()) {
        if (!block.isVisible())
            continue;
        const QRect cursor = editor->cursorRect(QTextCursor(block));
        const int top = viewportTop + cursor.top();
        if (top >= viewportEnd)
            break;
        // Allow the whole first visual line, but never its wrapped continuations.
        const int end = top + qMax(cursor.height(), fontHeight);
        if (end <= viewportTop)
            continue;
        const bool isCurrent = block == editor->textCursor().block();
        lines.append({block.blockNumber() + 1, top, end,
                      top >= viewportTop && top + fontHeight <= viewportEnd, isCurrent});
        painter.setPen(isCurrent ? current : normal);
        painter.drawText(0, top, gutter->width() - 6, fontHeight,
                         Qt::AlignRight | Qt::AlignVCenter,
                         QString::number(block.blockNumber() + 1));
    }
    painter.end();
    const QImage expected = expectedPixmap.toImage().convertToFormat(QImage::Format_ARGB32);

    ASSERT_FALSE(lines.isEmpty());
    const qreal dpr = actual.devicePixelRatio();
    auto ink = [&](const QImage &image, int y) {
        int sum = 0;
        for (int x = 0; x < image.width(); ++x) {
            const int d = colorDistance(image.pixelColor(x, y), bg);
            if (d > 30)
                sum += d;
        }
        return sum;
    };
    auto physical = [&](int logical, int limit) {
        return qBound(0, qRound(logical * dpr), limit);
    };

    QVector<int> actualInk(actual.height());
    QVector<int> expectedInk(actual.height());
    int misplaced = 0;
    int firstMisplaced = -1;
    QString actualRows;
    bool inInk = false;
    for (int y = 0; y < actual.height(); ++y) {
        actualInk[y] = ink(actual, y);
        expectedInk[y] = ink(expected, y);
        if (actualInk[y] && !inInk)
            actualRows += QString(" %1-").arg(y);
        if (!actualInk[y] && inInk)
            actualRows += QString::number(y - 1);
        inInk = actualInk[y] != 0;

        if (actualInk[y]) {
            bool allowed = false;
            for (const PaintedLine &line : lines) {
                const int top = physical(qMax(line.top, viewportTop), actual.height());
                const int end = physical(qMin(line.end, viewportEnd), actual.height());
                if (y >= top && y < end) {
                    allowed = true;
                    break;
                }
            }
            if (!allowed) {
                ++misplaced;
                if (firstMisplaced < 0)
                    firstMisplaced = y;
            }
        }
    }
    if (inInk)
        actualRows += QString::number(actual.height() - 1);

    QString expectedRows;
    for (const PaintedLine &line : lines)
        expectedRows += QString(" %1:%2-%3").arg(line.number).arg(line.top).arg(line.end);
    SCOPED_TRACE((QString("Actual ink rows:") + actualRows
                  + "; expected lines:" + expectedRows).toStdString());

    EXPECT_EQ(misplaced, 0) << "Line number painted outside the first line of a block; first row: "
                            << firstMisplaced;

    int currentContrast = -1;
    int otherContrast = -1;
    int checked = 0;
    for (const PaintedLine &line : lines) {
        if (!line.full)
            continue;
        const int top = physical(line.top, actual.height());
        const int end = physical(qMin(line.end, viewportEnd), actual.height());
        double actualSum = 0, expectedSum = 0;
        double actualMoment = 0, expectedMoment = 0;
        int contrast = 0;
        for (int y = top; y < end; ++y) {
            actualSum += actualInk[y];
            expectedSum += expectedInk[y];
            actualMoment += double(y) * actualInk[y];
            expectedMoment += double(y) * expectedInk[y];
            for (int x = 0; x < actual.width(); ++x)
                contrast = qMax(contrast, colorDistance(actual.pixelColor(x, y), bg));
        }
        ASSERT_GT(expectedSum, 0) << "Reference number was not rendered: " << line.number;
        EXPECT_GT(actualSum, 0) << "Missing line number " << line.number;
        if (actualSum > 0 && expectedSum > 0) {
            EXPECT_NEAR(actualMoment / actualSum / dpr, expectedMoment / expectedSum / dpr, 2.0)
                << "Line number " << line.number << " is not aligned with its text";
        }
        if (line.current)
            currentContrast = contrast;
        else
            otherContrast = qMax(otherContrast, contrast);
        ++checked;
    }
    EXPECT_GT(checked, 0);
    if (currentContrast >= 0 && otherContrast >= 0) {
        EXPECT_GT(currentContrast, otherContrast) << "Current line number is not highlighted";
    }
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

TEST(PlainTextEditorTest, OpensTextFilesWithoutMarkdownFormatting) {
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const bool hadEnv = qEnvironmentVariableIsSet("LGNREADER_CONFIG_DIR");
    const QByteArray oldEnv = qgetenv("LGNREADER_CONFIG_DIR");
    qputenv("LGNREADER_CONFIG_DIR", dir.path().toUtf8());
    {
        const QString txt = dir.filePath("notes.txt");
        const QString md = dir.filePath("notes.md");
        for (const QString &path : {txt, md}) {
            QFile f(path);
            ASSERT_TRUE(f.open(QIODevice::WriteOnly));
            f.write("# Heading\n- item");
        }
        {
            MainWindow window;
            Editor *ed = window.findChild<Editor *>();
            ASSERT_NE(ed, nullptr);
            window.openFile(md);
            EXPECT_FALSE(ed->isPlainTextMode());
            ed->highlighter()->rehighlight();
            EXPECT_FALSE(ed->document()->firstBlock().layout()->formats().isEmpty());

            window.openFile(txt);
            EXPECT_TRUE(ed->isPlainTextMode());
            EXPECT_EQ(ed->toPlainText(), "# Heading\n- item");
            ed->highlighter()->rehighlight();
            EXPECT_TRUE(ed->document()->firstBlock().layout()->formats().isEmpty());

            window.openFile(md);
            EXPECT_FALSE(ed->isPlainTextMode());
            ed->highlighter()->rehighlight();
            EXPECT_FALSE(ed->document()->firstBlock().layout()->formats().isEmpty());
        }
        Preferences prefs(dir.path());
        Editor editor(&prefs);
        editor.setPlainTextMode(true);
        editor.setPlainText("- item");
        editor.moveCursor(QTextCursor::End);
        QTest::keyClick(&editor, Qt::Key_Return);
        EXPECT_EQ(editor.toPlainText(), "- item\n");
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
