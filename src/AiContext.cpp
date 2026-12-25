#include "AiContext.h"

#include <QRegularExpression>

namespace AiContext {

static int longestBacktickRun(const QString &text)
{
    int maxRun = 0;
    int current = 0;
    for (QChar ch : text) {
        if (ch == QLatin1Char('`')) {
            ++current;
            if (current > maxRun)
                maxRun = current;
        } else {
            current = 0;
        }
    }
    return maxRun;
}

QString formatSnippet(const QString &filePath,
                      const QString &selectedText,
                      int startLine,
                      int endLine)
{
    QString fileRef = filePath.isEmpty()
        ? QStringLiteral("<unsaved document>")
        : QStringLiteral("`%1`").arg(filePath);

    if (selectedText.trimmed().isEmpty()) {
        return QStringLiteral("File: %1").arg(fileRef);
    }

    QString header = QStringLiteral("File: %1").arg(fileRef);
    if (startLine > 0) {
        if (endLine > startLine) {
            header += QStringLiteral(" (lines %1-%2)").arg(startLine).arg(endLine);
        } else {
            header += QStringLiteral(" (line %1)").arg(startLine);
        }
    }

    int fenceLen = qMax(3, longestBacktickRun(selectedText) + 1);
    QString fence(fenceLen, QLatin1Char('`'));

    QString body = selectedText;
    // Normalize Qt paragraph separator if copied from QTextCursor::selectedText()
    body.replace(QChar(0x2029), QLatin1Char('
'));

    QString out = header + QStringLiteral("

") + fence + QStringLiteral("markdown
") + body;
    if (!body.endsWith(QLatin1Char('
')))
        out += QLatin1Char('
');
    out += fence + QLatin1Char('
');
    return out;
}

QPair<int, int> locateTextLines(const QString &fullMarkdown, const QString &needle)
{
    QString trimmed = needle.trimmed();
    if (fullMarkdown.isEmpty() || trimmed.isEmpty())
        return {0, 0};

    QString query = trimmed;
    int firstIdx = fullMarkdown.indexOf(query);
    if (firstIdx < 0 && query.contains(QLatin1Char('
'))) {
        // Fallback to first non-empty line if multiline rendered text doesn't match raw syntax
        const QStringList lines = query.split(QLatin1Char('
'), Qt::SkipEmptyParts);
        if (!lines.isEmpty()) {
            query = lines.first().trimmed();
            firstIdx = fullMarkdown.indexOf(query);
        }
    }

    if (firstIdx < 0)
        return {0, 0};

    // Require unique match so we never report misleading line numbers
    int secondIdx = fullMarkdown.indexOf(query, firstIdx + 1);
    if (secondIdx >= 0)
        return {0, 0};

    int startLine = fullMarkdown.left(firstIdx).count(QLatin1Char('
')) + 1;
    int spanNewlines = trimmed.count(QLatin1Char('
'));
    int endLine = startLine + spanNewlines;
    return {startLine, endLine};
}

} // namespace AiContext
