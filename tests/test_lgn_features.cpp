#include <gtest/gtest.h>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTextStream>

#include "AiContext.h"
#include "CliOptions.h"
#include "Preferences.h"
#include "MarkdownRenderer.h"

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
        EXPECT_EQ(p.shortcutToggleEditor(), "Ctrl+Shift+E");
        EXPECT_EQ(p.shortcutTogglePreview(), "Ctrl+Shift+P");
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

    QString iniPath = QDir(dir.path()).filePath("settings.ini");
    EXPECT_TRUE(QFile::exists(iniPath));

    Preferences p2(dir.path());
    EXPECT_EQ(p2.shortcutToggleEditor(), "Alt+1");
    EXPECT_FALSE(p2.windowEditorVisible());
    EXPECT_TRUE(p2.windowPreviewVisible());
    EXPECT_FALSE(p2.editorAutoReload());

    p2.resetShortcutsToDefaults();
    EXPECT_EQ(p2.shortcutToggleEditor(), "Ctrl+Shift+E");
}

TEST(LgnPreferencesTest, CustomThemeDiscoveryAndCheckConfig) {
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    ASSERT_TRUE(Preferences::ensureConfigDirectories(dir.path()));

    QFile edFile(QDir(dir.path()).filePath("themes/editor/CyberNeon.style"));
    ASSERT_TRUE(edFile.open(QIODevice::WriteOnly | QIODevice::Text));
    QTextStream(&edFile) << "editor\nforeground: eee8d5\nbackground: 002b36\ncaret: 2aa198\n";
    edFile.close();

    QFile pvFile(QDir(dir.path()).filePath("themes/preview/CyberNeon.css"));
    ASSERT_TRUE(pvFile.open(QIODevice::WriteOnly | QIODevice::Text));
    QTextStream(&pvFile) << "body { background: #002b36; color: #eee8d5; }\n";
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
    QString out = AiContext::formatSnippet(R"(C:\docs\spec.md)", "");
    EXPECT_EQ(out, QStringLiteral("File: `C:\\docs\\spec.md`"));
}

TEST(AiContextTest, SelectionWithNestedBackticksUsesLongerFence) {
    QString snippet = QStringLiteral("Example:\n```python\nprint(1)\n```");
    QString out = AiContext::formatSnippet("/work/a.md", snippet, 10, 13);
    EXPECT_TRUE(out.startsWith(QStringLiteral("File: `/work/a.md` (lines 10-13)\n\n````markdown\n")));
    EXPECT_TRUE(out.endsWith(QStringLiteral("\n````\n")));
}

TEST(AiContextTest, LocateTextLinesUniqueVsAmbiguous) {
    QString md = "# Title\n\nFirst line\nUnique target\nRepeated\nRepeated\n";
    auto u = AiContext::locateTextLines(md, "Unique target");
    EXPECT_EQ(u.first, 4);
    EXPECT_EQ(u.second, 4);

    auto a = AiContext::locateTextLines(md, "Repeated");
    EXPECT_EQ(a.first, 0);
    EXPECT_EQ(a.second, 0);
}

TEST(CliTest, ParseArgsMinimal) {
    CliOptions opts = Cli::parseArgs({"LgnReader.exe", "--minimal", "--mode", "preview", "report.md"});
    EXPECT_TRUE(opts.errorMessage.isEmpty());
    EXPECT_TRUE(opts.minimal);
    EXPECT_EQ(opts.mode, LaunchMode::PreviewOnly);
    EXPECT_EQ(opts.filePath, "report.md");

    CliOptions plain = Cli::parseArgs({"LgnReader.exe", "report.md"});
    EXPECT_FALSE(plain.minimal);
}

TEST(LgnPreferencesTest, MinimalUiAndShortcutPersistence) {
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    {
        Preferences p(dir.path());
        EXPECT_FALSE(p.windowMinimalUi());
        EXPECT_EQ(p.shortcutToggleMinimalUi(), "Ctrl+Shift+M");
        p.setWindowMinimalUi(true);
        p.setShortcutToggleMinimalUi("Ctrl+Shift+Z");
        p.sync();
    }
    Preferences p2(dir.path());
    EXPECT_TRUE(p2.windowMinimalUi());
    EXPECT_EQ(p2.shortcutToggleMinimalUi(), "Ctrl+Shift+Z");
}

TEST(LgnPreferencesTest, OldAltDefaultsMigrateToCtrlShift) {
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    Preferences p(dir.path());
    p.setShortcutToggleEditor("Alt+E");
    p.setShortcutTogglePreview("Alt+P");
    EXPECT_EQ(p.shortcutToggleEditor(), "Ctrl+Shift+E");
    EXPECT_EQ(p.shortcutTogglePreview(), "Ctrl+Shift+P");
}

TEST(RendererTest, SolarizedDarkCssIsInjected) {
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    Preferences prefs(dir.path());
    prefs.setHtmlStyleName("Solarized (Dark)");
    MarkdownRenderer renderer(&prefs);
    QString html = renderer.renderFullPage("# Hello\n\nSolarized preview", "t");
    EXPECT_TRUE(html.contains("<style>"));
    EXPECT_TRUE(html.contains("002b36")) << html.left(500).toStdString();
}

static QString loadBuiltInPreviewCss(const QString &themeName) {
    QFile file(QStringLiteral(":/styles/%1.css").arg(themeName));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll());
}

static bool cssHasSelector(const QString &css, const QString &selector) {
    const QRegularExpression re(
        QStringLiteral(R"((^|[\s,{>+~])%1\b)").arg(QRegularExpression::escape(selector)));
    return css.contains(re);
}

TEST(RendererTest, SolarizedCssIncludesTableRules) {
    const QString dark = loadBuiltInPreviewCss(QStringLiteral("Solarized (Dark)"));
    const QString light = loadBuiltInPreviewCss(QStringLiteral("Solarized (Light)"));
    ASSERT_FALSE(dark.isEmpty());
    ASSERT_FALSE(light.isEmpty());

    for (const QString &css : {dark, light}) {
        EXPECT_TRUE(cssHasSelector(css, QStringLiteral("table"))) << css.toStdString();
        EXPECT_TRUE(cssHasSelector(css, QStringLiteral("thead"))) << css.toStdString();
        EXPECT_TRUE(cssHasSelector(css, QStringLiteral("th"))) << css.toStdString();
        EXPECT_TRUE(cssHasSelector(css, QStringLiteral("td"))) << css.toStdString();
        EXPECT_TRUE(css.contains(QStringLiteral("border-collapse: collapse")));
        EXPECT_TRUE(css.contains(QStringLiteral("padding: 6px 12px")));
        EXPECT_TRUE(css.contains(QStringLiteral("overflow-x: auto")));
        EXPECT_TRUE(css.contains(QStringLiteral("max-width: 100%")));
        EXPECT_TRUE(css.contains(QStringLiteral("nth-child")));
    }

    EXPECT_TRUE(dark.contains(QStringLiteral("#002b36")));
    EXPECT_TRUE(dark.contains(QStringLiteral("#073642")));
    EXPECT_TRUE(dark.contains(QStringLiteral("#586e75")));
    EXPECT_TRUE(dark.contains(QStringLiteral("#094656")));
    EXPECT_TRUE(dark.contains(QStringLiteral("#93a1a1")) || dark.contains(QStringLiteral("#b58900")));

    EXPECT_TRUE(light.contains(QStringLiteral("#fdf6e3")));
    EXPECT_TRUE(light.contains(QStringLiteral("#eee8d5")));
    EXPECT_TRUE(light.contains(QStringLiteral("#93a1a1")));
}

TEST(RendererTest, BuiltInPreviewThemesIncludeTableRules) {
    for (const QString &theme : Preferences::builtInPreviewThemes()) {
        const QString css = loadBuiltInPreviewCss(theme);
        ASSERT_FALSE(css.isEmpty()) << theme.toStdString();
        EXPECT_TRUE(cssHasSelector(css, QStringLiteral("table"))) << theme.toStdString();
        EXPECT_TRUE(cssHasSelector(css, QStringLiteral("th"))) << theme.toStdString();
        EXPECT_TRUE(cssHasSelector(css, QStringLiteral("td"))) << theme.toStdString();
    }
}

TEST(RendererTest, SolarizedPreviewInjectsTableCss) {
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    Preferences prefs(dir.path());
    prefs.setHtmlStyleName("Solarized (Dark)");
    MarkdownRenderer renderer(&prefs);
    const QString md = QStringLiteral(
        "| Name | Value |\n"
        "| --- | --- |\n"
        "| alpha | 1 |\n"
        "| beta | 2 |\n");
    const QString html = renderer.renderFullPage(md, "tables");
    EXPECT_TRUE(html.contains(QStringLiteral("<table"))) << html.toStdString();
    EXPECT_TRUE(html.contains(QStringLiteral("<th"))) << html.toStdString();
    EXPECT_TRUE(html.contains(QStringLiteral("<td"))) << html.toStdString();
    EXPECT_TRUE(html.contains(QStringLiteral("border-collapse: collapse")));
    EXPECT_TRUE(html.contains(QStringLiteral("#073642")));
}


TEST(CliTest, ParseArgsThemeDayAndNight) {
    CliOptions day = Cli::parseArgs({"LgnReader.exe", "--theme", "day", "doc.md"});
    EXPECT_TRUE(day.errorMessage.isEmpty());
    EXPECT_EQ(day.theme, LaunchTheme::Day);
    EXPECT_EQ(day.filePath, "doc.md");

    CliOptions night = Cli::parseArgs({"LgnReader.exe", "--theme", "NIGHT"});
    EXPECT_TRUE(night.errorMessage.isEmpty());
    EXPECT_EQ(night.theme, LaunchTheme::Night);

    CliOptions bad = Cli::parseArgs({"LgnReader.exe", "--theme", "twilight"});
    EXPECT_FALSE(bad.errorMessage.isEmpty());
}

TEST(LgnPreferencesTest, DayNightThemePairsToggleAndPersistence) {
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    {
        Preferences p(dir.path());
        EXPECT_EQ(p.dayEditorTheme(), "Solarized (Light)+");
        EXPECT_EQ(p.dayPreviewTheme(), "Solarized (Light)");
        EXPECT_EQ(p.nightEditorTheme(), "Solarized (Dark)+");
        EXPECT_EQ(p.nightPreviewTheme(), "Solarized (Dark)");
        EXPECT_EQ(p.shortcutToggleDayNight(), "Ctrl+Shift+T");
        EXPECT_FALSE(p.editorVimMode());

        p.applyNightTheme();
        EXPECT_TRUE(p.isNightThemeActive());
        EXPECT_EQ(p.editorStyleName(), "Solarized (Dark)+");
        EXPECT_EQ(p.htmlStyleName(), "Solarized (Dark)");

        bool nowNight = p.toggleDayNightTheme();
        EXPECT_FALSE(nowNight);
        EXPECT_FALSE(p.isNightThemeActive());
        EXPECT_EQ(p.editorStyleName(), "Solarized (Light)+");
        EXPECT_EQ(p.htmlStyleName(), "Solarized (Light)");

        p.setEditorVimMode(true);
        p.sync();
    }

    Preferences p2(dir.path());
    EXPECT_TRUE(p2.editorVimMode());
    EXPECT_EQ(p2.editorStyleName(), "Solarized (Light)+");

    ConfigCheckResult res = Cli::checkConfig(dir.path());
    EXPECT_TRUE(res.ok) << res.formatReport().toStdString();
}


TEST(LgnPreferencesTest, LegacyEasterEggMascotKeyIsIgnoredCleanly) {
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    QFile ini(dir.path() + "/settings.ini");
    ASSERT_TRUE(ini.open(QIODevice::WriteOnly | QIODevice::Text));
    ini.write("[EasterEgg]\nmascot=never\n\n[editor]\nvimMode=true\n");
    ini.close();

    Preferences p(dir.path());
    EXPECT_TRUE(p.editorVimMode());

    ConfigCheckResult res = Cli::checkConfig(dir.path());
    EXPECT_TRUE(res.ok) << res.formatReport().toStdString();
}


TEST(LgnPreferencesTest, ShowWelcomeDefaultPersistenceAndCheckConfig) {
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());

    {
        Preferences p(dir.path());
        EXPECT_TRUE(p.generalShowWelcome());
        EXPECT_EQ(p.shortcutPaste(), "Ctrl+Shift+V");

        p.setGeneralShowWelcome(false);
        p.setShortcutPaste("Ctrl+Alt+V");
        p.sync();
    }

    Preferences p2(dir.path());
    EXPECT_FALSE(p2.generalShowWelcome());
    EXPECT_EQ(p2.shortcutPaste(), "Ctrl+Alt+V");

    ConfigCheckResult okRes = Cli::checkConfig(dir.path());
    EXPECT_TRUE(okRes.ok) << okRes.formatReport().toStdString();
    EXPECT_TRUE(okRes.formatReport().contains("general/showWelcome"));

    // Invalid boolean value in general/showWelcome must fail --check-config
    QFile ini(dir.path() + "/settings.ini");
    ASSERT_TRUE(ini.open(QIODevice::WriteOnly | QIODevice::Text));
    ini.write("[general]\nshowWelcome=banana\n");
    ini.close();

    ConfigCheckResult badRes = Cli::checkConfig(dir.path());
    EXPECT_FALSE(badRes.ok);
    EXPECT_TRUE(badRes.formatReport().contains("general/showWelcome"));
}

TEST(LgnPreferencesTest, ShortcutPasteConflictDetectionInCheckConfig) {
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    QFile ini(dir.path() + "/settings.ini");
    ASSERT_TRUE(ini.open(QIODevice::WriteOnly | QIODevice::Text));
    ini.write("[Shortcuts]\npaste=Ctrl+Shift+C\ncopyForAi=Ctrl+Shift+C\n");
    ini.close();

    ConfigCheckResult res = Cli::checkConfig(dir.path());
    EXPECT_TRUE(res.ok);
    EXPECT_TRUE(res.formatReport().contains("Shortcut conflict"));
}

int main(int argc, char **argv) {
    Q_INIT_RESOURCE(windown3000);
    QCoreApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
