#include "MarkdownTableFormatter.h"

#include <QRegularExpression>

namespace {

bool isFenceLine(const QString &line)
{
    const QString t = line.trimmed();
    return t.startsWith(QLatin1String("```")) || t.startsWith(QLatin1String("~~~"));
}

QString unescapePipes(QString cell)
{
    cell.replace(QLatin1String("\\|"), QLatin1String("|"));
    return cell;
}

QString escapePipes(QString cell)
{
    cell.replace(QLatin1Char('|'), QLatin1String("\\|"));
    return cell;
}

QString padCell(const QString &text, int width, MarkdownTableFormatter::Align align)
{
    const int pad = qMax(0, width - text.size());
    switch (align) {
    case MarkdownTableFormatter::Align::Right:
        return QString(pad, QLatin1Char(' ')) + text;
    case MarkdownTableFormatter::Align::Center: {
        const int left = pad / 2;
        const int right = pad - left;
        return QString(left, QLatin1Char(' ')) + text + QString(right, QLatin1Char(' '));
    }
    case MarkdownTableFormatter::Align::Left:
    case MarkdownTableFormatter::Align::None:
    default:
        return text + QString(pad, QLatin1Char(' '));
    }
}

} // namespace

bool MarkdownTableFormatter::isTableRow(const QString &line)
{
    if (isFenceLine(line))
        return false;
    const QString t = line.trimmed();
    if (t.isEmpty())
        return false;
    // A table row must contain at least one unescaped pipe.
    bool escaped = false;
    int pipes = 0;
    for (int i = 0; i < t.size(); ++i) {
        const QChar ch = t.at(i);
        if (escaped) {
            escaped = false;
            continue;
        }
        if (ch == QLatin1Char('\\')) {
            escaped = true;
            continue;
        }
        if (ch == QLatin1Char('|'))
            ++pipes;
    }
    return pipes >= 1;
}

bool MarkdownTableFormatter::isSeparatorRow(const QString &line)
{
    if (!isTableRow(line))
        return false;
    const QStringList cells = splitCells(line);
    if (cells.isEmpty())
        return false;
    static const QRegularExpression sepRe(QStringLiteral("^:?-{1,}:?$"));
    for (QString cell : cells) {
        cell = cell.trimmed();
        cell.remove(QLatin1Char(' '));
        if (!sepRe.match(cell).hasMatch())
            return false;
    }
    return true;
}

QStringList MarkdownTableFormatter::splitCells(const QString &line)
{
    QString t = line.trimmed();
    if (t.startsWith(QLatin1Char('|')))
        t.remove(0, 1);
    if (t.endsWith(QLatin1Char('|'))) {
        // Keep a trailing escaped pipe as cell content.
        if (!(t.size() >= 2 && t.at(t.size() - 2) == QLatin1Char('\\')))
            t.chop(1);
    }

    QStringList cells;
    QString current;
    bool escaped = false;
    for (int i = 0; i < t.size(); ++i) {
        const QChar ch = t.at(i);
        if (escaped) {
            current.append(ch);
            escaped = false;
            continue;
        }
        if (ch == QLatin1Char('\\')) {
            current.append(ch);
            escaped = true;
            continue;
        }
        if (ch == QLatin1Char('|')) {
            cells.append(unescapePipes(current.trimmed()));
            current.clear();
            continue;
        }
        current.append(ch);
    }
    cells.append(unescapePipes(current.trimmed()));
    return cells;
}

MarkdownTableFormatter::Align MarkdownTableFormatter::parseAlign(const QString &separatorCell)
{
    QString cell = separatorCell.trimmed();
    cell.remove(QLatin1Char(' '));
    const bool left = cell.startsWith(QLatin1Char(':'));
    const bool right = cell.endsWith(QLatin1Char(':'));
    if (left && right)
        return Align::Center;
    if (right)
        return Align::Right;
    if (left)
        return Align::Left;
    return Align::None;
}

QString MarkdownTableFormatter::alignmentMarker(Align align, int width)
{
    const int w = qMax(3, width);
    switch (align) {
    case Align::Center: {
        if (w <= 2)
            return QStringLiteral(":-:");
        return QLatin1Char(':') + QString(w - 2, QLatin1Char('-')) + QLatin1Char(':');
    }
    case Align::Right:
        return QString(w - 1, QLatin1Char('-')) + QLatin1Char(':');
    case Align::Left:
        return QLatin1Char(':') + QString(w - 1, QLatin1Char('-'));
    case Align::None:
    default:
        return QString(w, QLatin1Char('-'));
    }
}

QString MarkdownTableFormatter::formatTableLines(const QStringList &lines)
{
    if (lines.size() < 2)
        return lines.join(QLatin1Char('\n'));

    QVector<QStringList> rows;
    rows.reserve(lines.size());
    int cols = 0;
    for (const QString &line : lines) {
        QStringList cells = splitCells(line);
        cols = qMax(cols, cells.size());
        rows.append(cells);
    }
    if (cols <= 0)
        return lines.join(QLatin1Char('\n'));

    for (QStringList &row : rows) {
        while (row.size() < cols)
            row.append(QString());
    }

    QVector<Align> aligns(cols, Align::None);
    const QStringList sepCells = splitCells(lines.at(1));
    for (int c = 0; c < cols; ++c) {
        if (c < sepCells.size())
            aligns[c] = parseAlign(sepCells.at(c));
    }

    QVector<int> widths(cols, 3);
    for (int r = 0; r < rows.size(); ++r) {
        if (r == 1)
            continue; // separator width is derived from content columns
        for (int c = 0; c < cols; ++c)
            widths[c] = qMax(widths[c], rows[r].at(c).size());
    }
    // Alignment markers need room for the colons.
    for (int c = 0; c < cols; ++c) {
        if (aligns[c] == Align::Center)
            widths[c] = qMax(widths[c], 3);
        else if (aligns[c] == Align::Left || aligns[c] == Align::Right)
            widths[c] = qMax(widths[c], 3);
        else
            widths[c] = qMax(widths[c], 3);
    }

    QStringList out;
    out.reserve(rows.size());
    for (int r = 0; r < rows.size(); ++r) {
        QString line = QStringLiteral("|");
        for (int c = 0; c < cols; ++c) {
            line += QLatin1Char(' ');
            if (r == 1)
                line += alignmentMarker(aligns[c], widths[c]);
            else
                line += padCell(escapePipes(rows[r].at(c)), widths[c], aligns[c] == Align::None
                                                                           ? Align::Left
                                                                           : aligns[c]);
            line += QLatin1Char(' ');
            line += QLatin1Char('|');
        }
        out.append(line);
    }
    return out.join(QLatin1Char('\n'));
}

QVector<MarkdownTableFormatter::TableRange> MarkdownTableFormatter::findTables(const QString &markdown)
{
    QVector<TableRange> tables;
    const QStringList lines = markdown.split(QLatin1Char('\n'));
    bool inFence = false;
    int i = 0;
    while (i < lines.size()) {
        if (isFenceLine(lines.at(i))) {
            inFence = !inFence;
            ++i;
            continue;
        }
        if (inFence) {
            ++i;
            continue;
        }
        if (i + 1 < lines.size() && isTableRow(lines.at(i)) && isSeparatorRow(lines.at(i + 1))) {
            TableRange range;
            range.startLine = i;
            i += 2;
            while (i < lines.size() && !inFence && isTableRow(lines.at(i)) && !isSeparatorRow(lines.at(i))) {
                if (isFenceLine(lines.at(i)))
                    break;
                ++i;
            }
            range.endLine = i;
            tables.append(range);
            continue;
        }
        ++i;
    }
    return tables;
}

QString MarkdownTableFormatter::formatAllTables(const QString &markdown)
{
    const QVector<TableRange> tables = findTables(markdown);
    if (tables.isEmpty())
        return markdown;

    const QStringList lines = markdown.split(QLatin1Char('\n'));
    QStringList out;
    int cursor = 0;
    for (const TableRange &range : tables) {
        while (cursor < range.startLine)
            out.append(lines.at(cursor++));
        QStringList block;
        for (int i = range.startLine; i < range.endLine; ++i)
            block.append(lines.at(i));
        out.append(formatTableLines(block).split(QLatin1Char('\n')));
        cursor = range.endLine;
    }
    while (cursor < lines.size())
        out.append(lines.at(cursor++));
    return out.join(QLatin1Char('\n'));
}

QString MarkdownTableFormatter::formatTableAtLine(const QString &markdown, int line)
{
    const QVector<TableRange> tables = findTables(markdown);
    const QStringList lines = markdown.split(QLatin1Char('\n'));
    for (const TableRange &range : tables) {
        if (line >= range.startLine && line < range.endLine) {
            QStringList out = lines;
            QStringList block;
            for (int i = range.startLine; i < range.endLine; ++i)
                block.append(lines.at(i));
            const QStringList formatted = formatTableLines(block).split(QLatin1Char('\n'));
            for (int i = 0; i < formatted.size(); ++i)
                out[range.startLine + i] = formatted.at(i);
            return out.join(QLatin1Char('\n'));
        }
    }
    return markdown;
}
