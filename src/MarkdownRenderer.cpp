#include "MarkdownRenderer.h"
#include "Preferences.h"

#include <QFile>
#include <QHash>
#include <QTextStream>
#include <QRegularExpression>

// Hoedown C headers
#include "document.h"
#include "html.h"
#include "buffer.h"

MarkdownRenderer::MarkdownRenderer(Preferences *prefs, QObject *parent)
    : QObject(parent)
    , m_prefs(prefs)
{
}

// ---------------------------------------------------------------------------
// Hoedown extension / flag mapping
// ---------------------------------------------------------------------------
unsigned int MarkdownRenderer::hoedownExtensions() const
{
    unsigned int ext = 0;
    if (m_prefs->extensionTables())        ext |= HOEDOWN_EXT_TABLES;
    if (m_prefs->extensionFencedCode())    ext |= HOEDOWN_EXT_FENCED_CODE;
    if (m_prefs->extensionAutolink())      ext |= HOEDOWN_EXT_AUTOLINK;
    if (m_prefs->extensionStrikethrough()) ext |= HOEDOWN_EXT_STRIKETHROUGH;
    if (m_prefs->extensionUnderline())     ext |= HOEDOWN_EXT_UNDERLINE;
    if (m_prefs->extensionSuperscript())   ext |= HOEDOWN_EXT_SUPERSCRIPT;
    if (m_prefs->extensionHighlight())     ext |= HOEDOWN_EXT_HIGHLIGHT;
    if (m_prefs->extensionFootnotes())     ext |= HOEDOWN_EXT_FOOTNOTES;
    // SmartyPants is applied as an HTML post-process via hoedown_html_smartypants.
    if (m_prefs->extensionMath()) {
        ext |= HOEDOWN_EXT_MATH;
        if (m_prefs->htmlMathJaxInlineDollar())
            ext |= HOEDOWN_EXT_MATH_EXPLICIT;
    }
    return ext;
}

unsigned int MarkdownRenderer::hoedownHtmlFlags() const
{
    unsigned int flags = 0;
    if (m_prefs->htmlHardWrap()) flags |= HOEDOWN_HTML_HARD_WRAP;
    // Note: HOEDOWN_HTML_USE_TASK_LIST and HOEDOWN_HTML_BLOCKCODE_LINE_NUMBERS
    // are MacDown-specific patches not in upstream Hoedown 3.0.7.
    // Task list rendering is handled via post-processing instead.
    return flags;
}

// ---------------------------------------------------------------------------
// Front-matter stripping (Jekyll YAML)
// ---------------------------------------------------------------------------
QString MarkdownRenderer::stripFrontMatter(const QString &markdown) const
{
    if (!m_prefs->htmlDetectFrontMatter())
        return markdown;

    static QRegularExpression re(R"(\A---\s*\n.*?\n---\s*\n)",
                                  QRegularExpression::DotMatchesEverythingOption);
    QString result = markdown;
    result.replace(re, QString());
    return result;
}

// ---------------------------------------------------------------------------
// Core rendering: Markdown → HTML body
// ---------------------------------------------------------------------------
QString MarkdownRenderer::renderToHtml(const QString &markdown) const
{
    if (m_plainText) {
        return QStringLiteral("<pre class=\"lgn-plain-text\" style=\"white-space: pre-wrap; overflow-wrap: anywhere;\">%1</pre>")
            .arg(markdown.toHtmlEscaped());
    }
    QString processed = stripFrontMatter(markdown);
    QByteArray utf8 = processed.toUtf8();

    hoedown_renderer *renderer = hoedown_html_renderer_new(
        static_cast<hoedown_html_flags>(hoedownHtmlFlags()), 0);
    if (!renderer) return QString();

    hoedown_document *doc = hoedown_document_new(
        renderer, static_cast<hoedown_extensions>(hoedownExtensions()), 16);
    if (!doc) {
        hoedown_html_renderer_free(renderer);
        return QString();
    }

    hoedown_buffer *buf = hoedown_buffer_new(utf8.size());
    if (!buf) {
        hoedown_document_free(doc);
        hoedown_html_renderer_free(renderer);
        return QString();
    }

    hoedown_document_render(doc, buf,
        reinterpret_cast<const uint8_t *>(utf8.constData()), utf8.size());

    QString html;
    if (m_prefs->extensionSmartyPants()) {
        hoedown_buffer *smart = hoedown_buffer_new(buf->size);
        if (smart) {
            hoedown_html_smartypants(smart, buf->data, buf->size);
            html = QString::fromUtf8(
                reinterpret_cast<const char *>(smart->data), static_cast<int>(smart->size));
            hoedown_buffer_free(smart);
        }
    }
    if (html.isNull()) {
        html = QString::fromUtf8(
            reinterpret_cast<const char *>(buf->data), static_cast<int>(buf->size));
    }

    hoedown_buffer_free(buf);
    hoedown_document_free(doc);
    hoedown_html_renderer_free(renderer);

    return postProcessHtml(html, markdown);
}

// ---------------------------------------------------------------------------
// Style tags for the preview page
// ---------------------------------------------------------------------------
QString MarkdownRenderer::buildStyleTags() const
{
    QString tags;

    // Preview CSS theme (custom themes/preview/<name>.css overrides built-in resources)
    QString stylePath = Preferences::resolvePreviewThemePath(
        m_prefs->htmlStyleName(), m_prefs->configDir());
    if (stylePath.isEmpty())
        stylePath = QStringLiteral(":/styles/%1.css").arg(m_prefs->htmlStyleName());
    QFile styleFile(stylePath);
    if (styleFile.open(QIODevice::ReadOnly)) {
        const QString css = QString::fromUtf8(styleFile.readAll());
        tags += QStringLiteral("<style>\n%1\n</style>\n").arg(css);

        // Re-assert the theme background after the theme stylesheet.
        // Some preview engines paint the page before late rules settle, and a
        // missing body background leaves the pane white.
        static QRegularExpression bgRe(
            QStringLiteral("html\\s+body\\s*\\{[^}]*background-color:\\s*([^;]+);"),
            QRegularExpression::CaseInsensitiveOption);
        QRegularExpressionMatch m = bgRe.match(css);
        if (!m.hasMatch()) {
            static QRegularExpression bgRe2(
                QStringLiteral("(?:^|\\n)body\\s*\\{[^}]*background-color:\\s*([^;]+);"),
                QRegularExpression::CaseInsensitiveOption);
            m = bgRe2.match(css);
        }
        if (m.hasMatch()) {
            const QString bg = m.captured(1).trimmed();
            tags += QStringLiteral(
                "<style>html, body { background-color: %1 !important; }</style>\n").arg(bg);
        }
    }

    if (m_prefs->htmlLineNumbers()) {
        tags += QStringLiteral(
            "<style>\n"
            "pre.lgn-line-numbers { position: relative; padding-left: 3.2em; }\n"
            "pre.lgn-line-numbers .lgn-ln {\n"
            "  position: absolute; left: 0; width: 2.6em; text-align: right;\n"
            "  opacity: 0.55; user-select: none; pointer-events: none;\n"
            "}\n"
            "</style>\n");
    }

    // Prism syntax highlighting theme
    if (m_prefs->htmlSyntaxHighlighting()) {
        QString prismTheme = m_prefs->htmlHighlightingThemeName();
        QString prismPath = QStringLiteral(":/prism/themes/prism-%1.css").arg(prismTheme);
        if (prismTheme == "default")
            prismPath = QStringLiteral(":/prism/themes/prism.css");
        QFile prismFile(prismPath);
        if (prismFile.open(QIODevice::ReadOnly)) {
            tags += QStringLiteral("<style>\n%1\n</style>\n")
                        .arg(QString::fromUtf8(prismFile.readAll()));
        }
    }

    return tags;
}

// ---------------------------------------------------------------------------
// Script tags for the preview page
// ---------------------------------------------------------------------------
QString MarkdownRenderer::buildScriptTags() const
{
    QString tags;

    // Preview interaction scripts
    tags += QStringLiteral(
        "<script>\n"
        // Double-click in preview → navigate to source
        // Only fires if the user double-clicked without dragging a selection
        "var _wd_mouseDownPos = null;\n"
        "document.addEventListener('mousedown', function(e) {\n"
        "  _wd_mouseDownPos = {x: e.clientX, y: e.clientY};\n"
        "});\n"
        "document.addEventListener('dblclick', function(e) {\n"
        "  if (_wd_mouseDownPos) {\n"
        "    var dx = Math.abs(e.clientX - _wd_mouseDownPos.x);\n"
        "    var dy = Math.abs(e.clientY - _wd_mouseDownPos.y);\n"
        "    if (dx > 5 || dy > 5) return;\n"  // ignore drag-selects
        "  }\n"
        "  var el = e.target.closest('h1,h2,h3,h4,h5,h6,p,li,td,th,blockquote,pre,code,span');\n"
        "  if (!el) return;\n"
        "  var text = el.textContent.trim().substring(0, 120);\n"
        "  if (!text) return;\n"
        "  var scrollH = document.documentElement.scrollHeight || 1;\n"
        "  var clickY = (document.documentElement.scrollTop + e.clientY) / scrollH;\n"
        "  window.location.href = 'x-windown-navigate://find/'\n"
        "    + encodeURIComponent(text) + '?pos=' + clickY.toFixed(4);\n"
        "});\n"
        "\n"
        // Intercept external link clicks — allow in-document anchors (#id)
        "document.addEventListener('click', function(e) {\n"
        "  var a = e.target.closest('a');\n"
        "  if (a && a.href) {\n"
        "    var href = a.getAttribute('href');\n"
        "    if (href && href.startsWith('#')) return;\n"
        "    e.preventDefault();\n"
        "    e.stopPropagation();\n"
        "  }\n"
        "}, true);\n"
        "\n"
        // Forward scroll events from preview to Qt for bidirectional sync
        "var _wd_scrollTimer = null;\n"
        "window.addEventListener('scroll', function() {\n"
        "  clearTimeout(_wd_scrollTimer);\n"
        "  _wd_scrollTimer = setTimeout(function() {\n"
        "    var h = document.documentElement.scrollHeight - document.documentElement.clientHeight;\n"
        "    if (h > 0) {\n"
        "      var frac = document.documentElement.scrollTop / h;\n"
        "      window.location.href = 'x-windown-scroll://pos/' + frac.toFixed(6);\n"
        "    }\n"
        "  }, 50);\n"
        "});\n"
        "</script>\n");

    // Prism core + autoloader
    if (m_prefs->htmlSyntaxHighlighting()) {
        QFile prismCore(":/prism/prism.js");
        if (prismCore.open(QIODevice::ReadOnly)) {
            tags += QStringLiteral("<script>\n%1\n</script>\n")
                        .arg(QString::fromUtf8(prismCore.readAll()));
        }
    }

    // MathJax
    if (m_prefs->htmlMathJax()) {
        tags += QStringLiteral(
            "<script type=\"text/x-mathjax-config\">\n"
            "MathJax.Hub.Config({\n"
            "  tex2jax: { inlineMath: [['\\\\(','\\\\)']]%1 },\n"
            "  showProcessingMessages: false,\n"
            "  messageStyle: 'none'\n"
            "});\n"
            "</script>\n"
            "<script src=\"https://cdnjs.cloudflare.com/ajax/libs/mathjax/2.7.3/MathJax.js?"
            "config=TeX-AMS-MML_HTMLorMML\"></script>\n")
            .arg(m_prefs->htmlMathJaxInlineDollar()
                     ? QStringLiteral(", displayMath: [['$$','$$'],['\\\\[','\\\\]']]")
                     : QString());
    }

    // Mermaid — prefer the bundled copy so preview works offline.
    if (m_prefs->htmlMermaid()) {
        QFile mermaidJs(":/extensions/mermaid.min.js");
        QFile mermaidInit(":/extensions/mermaid.init.js");
        if (mermaidJs.open(QIODevice::ReadOnly)) {
            tags += QStringLiteral("<script>\n%1\n</script>\n")
                        .arg(QString::fromUtf8(mermaidJs.readAll()));
        }
        if (mermaidInit.open(QIODevice::ReadOnly)) {
            tags += QStringLiteral("<script>\n%1\n</script>\n")
                        .arg(QString::fromUtf8(mermaidInit.readAll()));
        }
    }

    // Graphviz (Viz.js)
    if (m_prefs->htmlGraphviz()) {
        QFile vizJs(":/extensions/viz.js");
        QFile vizInit(":/extensions/viz.init.js");
        if (vizJs.open(QIODevice::ReadOnly)) {
            tags += QStringLiteral("<script>\n%1\n</script>\n")
                        .arg(QString::fromUtf8(vizJs.readAll()));
        }
        if (vizInit.open(QIODevice::ReadOnly)) {
            tags += QStringLiteral("<script>\n%1\n</script>\n")
                        .arg(QString::fromUtf8(vizInit.readAll()));
        }
    }

    // Task list interactivity
    if (m_prefs->htmlTaskList()) {
        QFile taskJs(":/extensions/tasklist.js");
        if (taskJs.open(QIODevice::ReadOnly)) {
            tags += QStringLiteral("<script>\n%1\n</script>\n")
                        .arg(QString::fromUtf8(taskJs.readAll()));
        }
    }

    // Re-run preview enhancers after an in-place DOM patch.
    QString refresh = QStringLiteral(
        "<script>\n"
        "window.lgnRefreshPreview = function() {\n"
        "  if (window.Prism && Prism.highlightAll) Prism.highlightAll();\n");
    if (m_prefs->htmlMathJax()) {
        refresh += QStringLiteral(
            "  if (window.MathJax && MathJax.Hub) MathJax.Hub.Queue(['Typeset', MathJax.Hub]);\n");
    }
    refresh += QStringLiteral(
        "  if (typeof window.lgnInitTaskList === 'function') window.lgnInitTaskList();\n"
        "  if (typeof window.lgnInitGraphviz === 'function') window.lgnInitGraphviz();\n"
        "  document.dispatchEvent(new Event('lgn-preview-updated'));\n"
        "};\n"
        "</script>\n");
    tags += refresh;

    return tags;
}

// ---------------------------------------------------------------------------
// Full HTML page wrapping
// ---------------------------------------------------------------------------
QString MarkdownRenderer::wrapInTemplate(const QString &bodyHtml, const QString &title) const
{
    QString titleTag;
    if (!title.isEmpty())
        titleTag = QStringLiteral("<title>%1</title>").arg(title.toHtmlEscaped());

    return QStringLiteral(
        "<!DOCTYPE html>\n<html>\n<head>\n"
        "<meta charset=\"utf-8\">\n"
        "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n"
        "%1\n%2\n"
        "</head>\n<body>\n<div id=\"lgn-content\">\n%3\n</div>\n%4\n</body>\n</html>")
        .arg(titleTag, buildStyleTags(), bodyHtml, buildScriptTags());
}

QString MarkdownRenderer::renderFullPage(const QString &markdown, const QString &title) const
{
    return wrapInTemplate(renderToHtml(markdown), title);
}

QString MarkdownRenderer::renderForExport(const QString &markdown, const QString &title) const
{
    // For export, render without live-reload scripts but keep styles
    QString body = renderToHtml(markdown);
    QString titleTag;
    if (!title.isEmpty())
        titleTag = QStringLiteral("<title>%1</title>").arg(title.toHtmlEscaped());

    return QStringLiteral(
        "<!DOCTYPE html>\n<html>\n<head>\n"
        "<meta charset=\"utf-8\">\n"
        "%1\n%2\n"
        "</head>\n<body>\n%3\n</body>\n</html>")
        .arg(titleTag, buildStyleTags(), body);
}

// ---------------------------------------------------------------------------
// Toggle checkbox in source markdown
// ---------------------------------------------------------------------------
QString MarkdownRenderer::toggleCheckbox(const QString &markdown, int index)
{
    static QRegularExpression re(R"(^(\s*[-*+]\s+)\[([ xX])\])",
                                  QRegularExpression::MultilineOption);
    QString result = markdown;
    int count = 0;

    auto it = re.globalMatch(result);
    while (it.hasNext()) {
        auto match = it.next();
        if (count == index) {
            QString checkChar = match.captured(2);
            QString replacement = (checkChar == " ")
                ? match.captured(1) + "[x]"
                : match.captured(1) + "[ ]";
            result.replace(match.capturedStart(), match.capturedLength(), replacement);
            break;
        }
        count++;
    }

    return result;
}

QColor MarkdownRenderer::previewBackgroundColor() const
{
    QString stylePath = Preferences::resolvePreviewThemePath(
        m_prefs->htmlStyleName(), m_prefs->configDir());
    if (stylePath.isEmpty())
        stylePath = QStringLiteral(":/styles/%1.css").arg(m_prefs->htmlStyleName());
    QFile styleFile(stylePath);
    if (styleFile.open(QIODevice::ReadOnly)) {
        const QString css = QString::fromUtf8(styleFile.readAll());
        static const QRegularExpression bgRe(
            QStringLiteral("(?:html\\s+body|(?:^|\\n)body)\\s*\\{[^}]*background-color:\\s*([^;]+);"),
            QRegularExpression::CaseInsensitiveOption);
        const QRegularExpressionMatch m = bgRe.match(css);
        if (m.hasMatch()) {
            QColor c(m.captured(1).trimmed());
            if (c.isValid())
                return c;
        }
    }
    return QColor(Qt::white);
}

QString MarkdownRenderer::previewStyleKey() const
{
    return QStringLiteral("%1|%2|%3|%4|%5|%6|%7|%8|%9|%10")
        .arg(m_prefs->htmlStyleName(),
             m_prefs->htmlHighlightingThemeName())
        .arg(m_prefs->htmlSyntaxHighlighting())
        .arg(m_prefs->htmlMathJax())
        .arg(m_prefs->htmlMathJaxInlineDollar())
        .arg(m_prefs->htmlMermaid())
        .arg(m_prefs->htmlGraphviz())
        .arg(m_prefs->htmlTaskList())
        .arg(m_prefs->htmlLineNumbers())
        .arg(m_prefs->htmlRendersTOC());
}

QString MarkdownRenderer::applySmartyPants(const QString &markdown) const
{
    QStringList lines = markdown.split(QLatin1Char('\n'));
    bool inFence = false;
    for (QString &line : lines) {
        const QString trimmed = line.trimmed();
        if (trimmed.startsWith(QLatin1String("```")) || trimmed.startsWith(QLatin1String("~~~"))) {
            inFence = !inFence;
            continue;
        }
        if (inFence)
            continue;

        QString out;
        bool inCode = false;
        for (int i = 0; i < line.size(); ++i) {
            const QChar ch = line.at(i);
            if (ch == QLatin1Char('`')) {
                inCode = !inCode;
                out.append(ch);
                continue;
            }
            if (inCode) {
                out.append(ch);
                continue;
            }
            if (ch == QLatin1Char('-') && i + 2 < line.size()
                && line.at(i + 1) == QLatin1Char('-') && line.at(i + 2) == QLatin1Char('-')) {
                out.append(QChar(0x2014)); // em dash
                i += 2;
                continue;
            }
            if (ch == QLatin1Char('-') && i + 1 < line.size() && line.at(i + 1) == QLatin1Char('-')) {
                out.append(QChar(0x2013)); // en dash
                i += 1;
                continue;
            }
            if (ch == QLatin1Char('"')) {
                const bool open = out.isEmpty() || out.at(out.size() - 1).isSpace()
                    || QStringLiteral("([{").contains(out.at(out.size() - 1));
                out.append(open ? QChar(0x201C) : QChar(0x201D));
                continue;
            }
            if (ch == QLatin1Char('\'')) {
                const bool open = out.isEmpty() || out.at(out.size() - 1).isSpace()
                    || QStringLiteral("([{").contains(out.at(out.size() - 1));
                out.append(open ? QChar(0x2018) : QChar(0x2019));
                continue;
            }
            out.append(ch);
        }
        line = out;
    }
    return lines.join(QLatin1Char('\n'));
}

QString MarkdownRenderer::renderTaskLists(const QString &html) const
{
    static const QRegularExpression itemRe(
        QStringLiteral("<li>(\\s*)\\[([ xX])\\]\\s*"),
        QRegularExpression::CaseInsensitiveOption);
    QString result;
    int last = 0;
    int index = 0;
    auto it = itemRe.globalMatch(html);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        result += html.mid(last, m.capturedStart() - last);
        const bool checked = m.captured(2).compare(QLatin1String("x"), Qt::CaseInsensitive) == 0;
        result += QStringLiteral(
                      "<li class=\"task-list-item\">%1"
                      "<input type=\"checkbox\" disabled data-checkbox-index=\"%2\"%3> ")
                      .arg(m.captured(1))
                      .arg(index++)
                      .arg(checked ? QStringLiteral(" checked") : QString());
        last = m.capturedEnd();
    }
    result += html.mid(last);
    return result;
}

QString MarkdownRenderer::renderTableOfContents(const QString &markdown) const
{
    static const QRegularExpression headingRe(QStringLiteral("^(#{1,6})\\s+(.+)$"));
    QStringList items;
    const QStringList lines = markdown.split(QLatin1Char('\n'));
    bool inFence = false;
    for (const QString &line : lines) {
        const QString trimmed = line.trimmed();
        if (trimmed.startsWith(QLatin1String("```")) || trimmed.startsWith(QLatin1String("~~~"))) {
            inFence = !inFence;
            continue;
        }
        if (inFence)
            continue;
        const QRegularExpressionMatch m = headingRe.match(line);
        if (!m.hasMatch())
            continue;
        const int level = m.captured(1).size();
        QString title = m.captured(2).trimmed();
        title.remove(QRegularExpression(QStringLiteral("[#]+$")));
        title = title.trimmed().toHtmlEscaped();
        items.append(QStringLiteral("<li class=\"toc-l%1\">%2</li>").arg(level).arg(title));
    }
    if (items.isEmpty())
        return QString();
    return QStringLiteral("<nav class=\"lgn-toc\"><strong>Contents</strong><ul>\n%1\n</ul></nav>\n")
        .arg(items.join(QLatin1Char('\n')));
}

QString MarkdownRenderer::addCodeLineNumbers(const QString &html) const
{
    static const QRegularExpression preRe(
        QStringLiteral("<pre><code([^>]*)>([\\s\\S]*?)</code></pre>"));
    QString result;
    int last = 0;
    auto it = preRe.globalMatch(html);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        result += html.mid(last, m.capturedStart() - last);
        const QString attrs = m.captured(1);
        const QString code = m.captured(2);
        const QStringList lines = code.split(QLatin1Char('\n'));
        QString numbered;
        int n = 1;
        for (int i = 0; i < lines.size(); ++i) {
            if (i == lines.size() - 1 && lines.at(i).isEmpty())
                break;
            numbered += QStringLiteral("<span class=\"lgn-ln\">%1</span>%2\n")
                            .arg(n++)
                            .arg(lines.at(i));
        }
        result += QStringLiteral("<pre class=\"lgn-line-numbers\"><code%1>%2</code></pre>")
                      .arg(attrs, numbered);
        last = m.capturedEnd();
    }
    result += html.mid(last);
    return result;
}

QString MarkdownRenderer::postProcessHtml(const QString &html, const QString &markdown) const
{
    QString out = html;
    if (m_prefs->htmlTaskList())
        out = renderTaskLists(out);
    if (m_prefs->htmlLineNumbers())
        out = addCodeLineNumbers(out);
    if (m_prefs->htmlRendersTOC()) {
        const QString toc = renderTableOfContents(stripFrontMatter(markdown));
        if (!toc.isEmpty()) {
            if (out.contains(QLatin1String("[TOC]")))
                out.replace(QLatin1String("[TOC]"), toc);
            else
                out.prepend(toc);
        }
    }
    return out;
}
