#pragma once

#include <QPair>
#include <QString>

namespace AiContext {

/// Format a selected snippet (or file reference when selection is empty)
/// as a clean Markdown block ready to paste into an AI agent chat.
QString formatSnippet(const QString &filePath,
                      const QString &selectedText,
                      int startLine = 0,
                      int endLine = 0);

/// Locate 1-based start and end line numbers for a text snippet inside fullMarkdown.
/// Returns {0, 0} if the snippet cannot be uniquely matched.
QPair<int, int> locateTextLines(const QString &fullMarkdown, const QString &needle);

} // namespace AiContext
