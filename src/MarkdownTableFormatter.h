#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

/// Aligns GFM Markdown tables (column widths, pipes, and :--- alignment markers).
/// Surrounding non-table text is preserved. Fenced code blocks are left untouched.
class MarkdownTableFormatter
{
public:
    enum class Align { Left, Center, Right, None };

    struct TableRange {
        int startLine = 0;   ///< 0-based inclusive
        int endLine = 0;     ///< 0-based exclusive
    };

    /// Format every Markdown table in @p markdown.
    static QString formatAllTables(const QString &markdown);

    /// Format the table that contains 0-based @p line. Returns @p markdown unchanged
    /// when the line is not inside a table.
    static QString formatTableAtLine(const QString &markdown, int line);

    /// Locate tables (header + separator + optional body rows).
    static QVector<TableRange> findTables(const QString &markdown);

    /// True when @p line looks like a GFM table row (contains a pipe, not a fence).
    static bool isTableRow(const QString &line);

    /// True when @p line is a table alignment separator (`---`, `:---`, `:---:`, `---:`).
    static bool isSeparatorRow(const QString &line);

    /// Split a table row into cells, honouring escaped pipes (`\|`).
    static QStringList splitCells(const QString &line);

    /// Format a contiguous block of table lines (header, separator, body).
    static QString formatTableLines(const QStringList &lines);

    static Align parseAlign(const QString &separatorCell);
    static QString alignmentMarker(Align align, int width);
};
