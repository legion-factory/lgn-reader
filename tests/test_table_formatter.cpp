#include <gtest/gtest.h>
#include <QCoreApplication>
#include "MarkdownTableFormatter.h"

TEST(TableFormatter, DetectsSeparatorAlignments) {
    EXPECT_EQ(MarkdownTableFormatter::parseAlign("---"), MarkdownTableFormatter::Align::None);
    EXPECT_EQ(MarkdownTableFormatter::parseAlign(":---"), MarkdownTableFormatter::Align::Left);
    EXPECT_EQ(MarkdownTableFormatter::parseAlign(":---:"), MarkdownTableFormatter::Align::Center);
    EXPECT_EQ(MarkdownTableFormatter::parseAlign("---:"), MarkdownTableFormatter::Align::Right);
}

TEST(TableFormatter, SplitCellsHonoursEscapedPipes) {
    const QStringList cells = MarkdownTableFormatter::splitCells("| a \\| b | c |");
    ASSERT_EQ(cells.size(), 2);
    EXPECT_EQ(cells.at(0), "a | b");
    EXPECT_EQ(cells.at(1), "c");
}

TEST(TableFormatter, AlignsSimpleTable) {
    const QString in =
        "| Name | Qty |\n"
        "|---|---|\n"
        "| Apple | 2 |\n"
        "| Banana | 10 |\n";
    const QString out = MarkdownTableFormatter::formatAllTables(in);
    EXPECT_TRUE(out.contains("| Name   | Qty |")) << out.toStdString();
    EXPECT_TRUE(out.contains("| ------ | --- |") || out.contains("| ------ | --- |")) << out.toStdString();
    EXPECT_TRUE(out.contains("| Apple  | 2   |") || out.contains("| Apple  | 2  |")) << out.toStdString();
    EXPECT_TRUE(out.contains("Banana")) << out.toStdString();

    const QStringList lines = out.split('\n');
    ASSERT_GE(lines.size(), 4);
    EXPECT_EQ(lines.at(0).size(), lines.at(1).size());
    EXPECT_EQ(lines.at(0).size(), lines.at(2).size());
    EXPECT_EQ(lines.at(0).size(), lines.at(3).size());
}

TEST(TableFormatter, PreservesAlignmentMarkers) {
    const QString in =
        "| L | C | R |\n"
        "| :--- | :---: | ---: |\n"
        "| a | b | c |\n";
    const QString out = MarkdownTableFormatter::formatAllTables(in);
    EXPECT_TRUE(out.contains(":--") || out.contains(":---")) << out.toStdString();
    EXPECT_TRUE(out.contains(":-") && out.contains("-:")) << out.toStdString();
    EXPECT_TRUE(out.contains("--:")) << out.toStdString();
}

TEST(TableFormatter, LeavesSurroundingTextAlone) {
    const QString in =
        "Intro paragraph\n"
        "\n"
        "| A | B |\n"
        "|---|---|\n"
        "| 1 | 2 |\n"
        "\n"
        "Outro paragraph\n";
    const QString out = MarkdownTableFormatter::formatAllTables(in);
    EXPECT_TRUE(out.startsWith("Intro paragraph\n"));
    EXPECT_TRUE(out.contains("Outro paragraph"));
    EXPECT_TRUE(out.contains("| A"));
}

TEST(TableFormatter, IgnoresTablesInsideFencedCode) {
    const QString in =
        "```\n"
        "| A | B |\n"
        "|---|---|\n"
        "| 1 | 2 |\n"
        "```\n";
    EXPECT_EQ(MarkdownTableFormatter::formatAllTables(in), in);
    EXPECT_TRUE(MarkdownTableFormatter::findTables(in).isEmpty());
}

TEST(TableFormatter, FormatTableAtLineOnlyTouchesThatTable) {
    const QString in =
        "| A | B |\n"
        "|---|---|\n"
        "| 1 | 2 |\n"
        "\n"
        "| Longer | X |\n"
        "|---|---|\n"
        "| y | z |\n";
    const QString out = MarkdownTableFormatter::formatTableAtLine(in, 5);
    EXPECT_TRUE(out.startsWith("| A | B |\n|---|---|"));
    EXPECT_TRUE(out.contains("| Longer | X"));
    EXPECT_FALSE(out.contains("| A      |"));
}

TEST(TableFormatter, FormatTableAtLineNoopOutsideTable) {
    const QString in = "Just a paragraph\nwith two lines\n";
    EXPECT_EQ(MarkdownTableFormatter::formatTableAtLine(in, 0), in);
}

TEST(TableFormatter, FormatsTwoTablesIndependently) {
    const QString in =
        "| A | B |\n"
        "|---|---|\n"
        "| 1 | 22 |\n"
        "\n"
        "| C | D |\n"
        "|---|---|\n"
        "| 333 | 4 |\n";
    const QString out = MarkdownTableFormatter::formatAllTables(in);
    EXPECT_EQ(MarkdownTableFormatter::findTables(out).size(), 2);
    EXPECT_TRUE(out.contains("22"));
    EXPECT_TRUE(out.contains("333"));
}

TEST(TableFormatter, SupportsTablesWithoutOuterPipes) {
    const QString in =
        "A | B\n"
        "--- | ---\n"
        "1 | 2\n";
    const QString out = MarkdownTableFormatter::formatAllTables(in);
    EXPECT_TRUE(out.contains("| A"));
    EXPECT_TRUE(out.contains("| 1"));
}

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
