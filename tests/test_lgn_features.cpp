#include <gtest/gtest.h>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTextStream>

#include "AiContext.h"
#include "CliOptions.h"
#include "Preferences.h"

// ---------------------------------------------------------------------------
// CLI file[:line] parsing (including Windows drive letters)
// ---------------------------------------------------------------------------
TEST(CliTest, ParseSimplePath) {
    auto t = Cli::parseFileTarget("notes.md");
    EXPECT_EQ(t.path, "notes.md");
    EXPECT_EQ(t.line, 0);
}

TEST(CliTest, ParseRelativePathWithLine) {
    auto t = Cli::parseFileTarget("docs/spec.md:42");
    EXPECT_EQ(t.path, "docs/spec.md");
    EXPECT_EQ(t.line, 42);
}

TEST(CliTest, ParseWindowsPathWithoutLine) {
    auto t = Cli::parseFileTarget(R"(C:\Users\andrey\docs\readme.md)");
    EXPECT_EQ(t.path, R"(C:\Users\andrey\docs\readme.md)");
    EXPECT_EQ(t.line, 0);
}

TEST(CliTest, ParseWindowsPathWithLine) {
    auto t = Cli::parseFileTarget(R"(C:\Users\andrey\docs\readme.md:128)");
    EXPECT_EQ(t.path, R"(C:\Users\andrey\docs\readme.md)");
    EXPECT_EQ(t.line, 128);
}

TEST(CliTest, ParseWindowsDriveRootOnlyDoesNotSplit) {
    auto t = Cli::parseFileTarget("C:123");
    EXPECT_EQ(t.path, "C:123");
    EXPECT_EQ(t.line, 0);
}

TEST(CliTest, ParseArgsModeAndLineOverride) {
    CliOptions opts = Cli::parseArgs({
        "LgnReader.exe",
        "--mode", "preview",
        "--line", "77",
        R"(C:\work\report.md:12)"
    });
    EXPECT_TRUE(opts.errorMessage.isEmpty());
    EXPECT_EQ(opts.mode, LaunchMode::PreviewOnly);
    EXPECT_EQ(opts.filePath, R"(C:\work\report.md)");
    EXPECT_EQ(opts.line, 77);
}

TEST(CliTest, ParseArgsInvalidMode) {
    CliOptions opts = Cli::parseArgs({"LgnReader.exe", "--mode", "invalid"});
    EXPECT_FALSE(opts.errorMessage.isEmpty());
}

TEST(CliTest, ParseArgsCheckConfigFlag) {
    CliOptions opts = Cli::parseArgs({"LgnReader.exe", "--check-config"});
    EXPECT_TRUE(opts.errorMessage.isEmpty());
    EXPECT_TRUE(opts.checkConfig);
}

// ---------------------------------------------------------------------------
// Preferences INI, Shortcuts, Pane Visibility, Custom Themes, Config Check
// ---------------------------------------------------------------------------
TEST(LgnPreferencesTest, VimSafeShortcutDefaultsAndPersistence) {
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());

    {
        Preferences p(dir.path());
        EXPECT_EQ(p.shortcutToggleEditor(), "Alt+E");
        EXPECT_EQ(p.shortcutTogglePreview(), "Alt+P");
        EXPECT_EQ(p.shortcutCopyForAi(), "Ctrl+Shift+C");
        EXPECT_EQ(p.shortcutShowShortcuts(), "F1");
        EXPECT_TRUE(p.editorAutoReload());
        EXPECT_TRUE(p.windowEditorVisible());
        EXPECT_TRUE(p.windowPreviewVisible());

        p.setShortcutToggleEditor("Alt+1");
        p.setWindowEditorVisible(false);
        p.setWindowPreviewVisible(true);
        p.setEditorAutoReload(false);
        p.sync();
    }

    // Verify written to text settings.ini and reloaded cleanly
    QString iniPath = QDir(dir.path()).filePath("settings.ini");
    EXPECT_TRUE(QFile::exists(iniPath));

    Preferences p2(dir.path());
    EXPECT_EQ(p2.shortcutToggleEditor(), "Alt+1");
    EXPECT_FALSE(p2.windowEditorVisible());
    EXPECT_TRUE(p2.windowPreviewVisible());
    EXPECT_FALSE(p2.editorAutoReload());

    p2.resetShortcutsToDefaults();
    EXPECT_EQ(p2.shortcutToggleEditor(), "Alt+E");
}

TEST(LgnPreferencesTest, CustomThemeDiscoveryAndCheckConfig) {
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    ASSERT_TRUE(Preferences::ensureConfigDirectories(dir.path()));

    // Write a custom editor theme and preview CSS
    QFile edFile(QDir(dir.path()).filePath("themes/editor/CyberNeon.style"));
    ASSERT_TRUE(edFile.open(QIODevice::WriteOnly | QIODevice::Text));
    QTextStream(&edFile) << "editor
foreground: eee8d5
background: 002b36
caret: 2aa198
";
    edFile.close();

    QFile pvFile(QDir(dir.path()).filePath("themes/preview/CyberNeon.css"));
    ASSERT_TRUE(pvFile.open(QIODevice::WriteOnly | QIODevice::Text));
    QTextStream(&pvFile) << "body { background: #002b36; color: #eee8d5; }
";
    pvFile.close();

    QStringList edThemes = Preferences::availableEditorThemes(dir.path());
    QStringList pvThemes = Preferences::availablePreviewThemes(dir.path());
    EXPECT_TRUE(edThemes.contains("CyberNeon"));
    EXPECT_TRUE(edThemes.contains("Solarized (Dark)"));
    EXPECT_TRUE(pvThemes.contains("CyberNeon"));
    EXPECT_TRUE(pvThemes.contains("Solarized (Dark)"));

    Preferences p(dir.path());
    p.setEditorStyleName("CyberNeon");
    p.setHtmlStyleName("CyberNeon");
    p.sync();

    ConfigCheckResult okRes = Cli::checkConfig(dir.path());
    EXPECT_TRUE(okRes.ok) << okRes.formatReport().toStdString();

    // Missing theme should fail checkConfig
    p.setEditorStyleName("NonExistentTheme123");
    p.sync();
    ConfigCheckResult badRes = Cli::checkConfig(dir.path());
    EXPECT_FALSE(badRes.ok);
    EXPECT_FALSE(badRes.errors.isEmpty());
}

// ---------------------------------------------------------------------------
// Copy Context for AI formatting
// ---------------------------------------------------------------------------
TEST(AiContextTest, EmptySelectionCopiesFilePathOnly) {
    QString out = AiContext::formatSnippet(R"(C:docsspec.md)", "");
    EXPECT_EQ(out, "File: `C:\docs\spec.md`");
}

TEST(AiContextTest, SelectionWithNestedBackticksUsesLongerFence) {
    QString snippet = "Example:
```python
print(1)
```";
    QString out = AiContext::formatSnippet("/work/a.md", snippet, 10, 13);
    EXPECT_TRUE(out.startsWith("File: `/work/a.md` (lines 10-13)

````markdown
"));
    EXPECT_TRUE(out.endsWith("
````
"));
}

TEST(AiContextTest, LocateTextLinesUniqueVsAmbiguous) {
    QString md = "# Title

First line
Unique target
Repeated
Repeated
";
    auto u = AiContext::locateTextLines(md, "Unique target");
    EXPECT_EQ(u.first, 4);
    EXPECT_EQ(u.second, 4);

    auto a = AiContext::locateTextLines(md, "Repeated");
    EXPECT_EQ(a.first, 0);
    EXPECT_EQ(a.second, 0);
}

int main(int argc, char **argv) {
    Q_INIT_RESOURCE(windown3000);
    QCoreApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
