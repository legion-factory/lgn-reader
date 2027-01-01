#pragma once

#include <QColor>
#include <QObject>
#include <QString>

class Preferences;

/// Wraps the Hoedown C library to convert Markdown to HTML.
/// Mirrors the rendering pipeline of MacDown 3000's MPRenderer.
class MarkdownRenderer : public QObject
{
    Q_OBJECT

public:
    explicit MarkdownRenderer(Preferences *prefs, QObject *parent = nullptr);

    /// Convert raw Markdown text to an HTML body fragment.
    QString renderToHtml(const QString &markdown) const;
    void setPlainText(bool plain) { m_plainText = plain; }

    /// Wrap the body HTML in the full page template (CSS, JS, etc.).
    QString wrapInTemplate(const QString &bodyHtml, const QString &title = QString()) const;

    /// Convenience: markdown → full HTML page ready for preview.
    QString renderFullPage(const QString &markdown, const QString &title = QString()) const;

    /// Get HTML suitable for export (no live-reload scripts).
    QString renderForExport(const QString &markdown, const QString &title = QString()) const;

    /// Toggle a task-list checkbox at the given index in the source markdown.
    /// Returns the modified markdown string.
    static QString toggleCheckbox(const QString &markdown, int index);

    /// Background color parsed from the active preview CSS (falls back to white).
    QColor previewBackgroundColor() const;

    /// Fingerprint of preview chrome (theme + enabled extensions). A change
    /// requires a full page reload; otherwise the preview can patch the DOM.
    QString previewStyleKey() const;

signals:
    void rendered(const QString &html);

private:
    QString buildStyleTags() const;
    QString buildScriptTags() const;
    unsigned int hoedownExtensions() const;
    unsigned int hoedownHtmlFlags() const;
    QString stripFrontMatter(const QString &markdown) const;
    QString applySmartyPants(const QString &markdown) const;
    QString postProcessHtml(const QString &html, const QString &markdown) const;
    QString renderTaskLists(const QString &html) const;
    QString renderTableOfContents(const QString &markdown) const;
    QString addCodeLineNumbers(const QString &html) const;

    Preferences *m_prefs;
    bool m_plainText = false;
};
