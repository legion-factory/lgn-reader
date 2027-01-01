#include "Document.h"
#include "MarkdownRenderer.h"
#include "Preferences.h"

#include <QFile>
#include <QFileInfo>
#include <QFileInfo>
#include <QTextStream>

Document::Document(Preferences *prefs, QObject *parent)
    : QObject(parent)
    , m_prefs(prefs)
    , m_renderer(new MarkdownRenderer(prefs, this))
{
    // Debounced render timer. 50ms re-rendered on nearly every keystroke and
    // forced a full preview navigation; 180ms keeps typing on the UI thread
    // while still feeling live.
    m_renderTimer.setSingleShot(true);
    m_renderTimer.setInterval(180);
    connect(&m_renderTimer, &QTimer::timeout, this, &Document::renderNow);

    // File watcher for external changes
    connect(&m_fileWatcher, &QFileSystemWatcher::fileChanged,
            this, &Document::onFileChanged);
}

// ---------------------------------------------------------------------------
// File operations
// ---------------------------------------------------------------------------
void Document::startNew(const QString &text)
{
    if (!m_fileWatcher.files().isEmpty())
        m_fileWatcher.removePaths(m_fileWatcher.files());

    m_markdown = text;
    m_filePath.clear();
    setModified(false);

    renderLater();
    emit titleChanged(title());
}

bool Document::open(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;

    QTextStream in(&file);
    in.setEncoding(QStringConverter::Utf8);
    m_markdown = in.readAll();
    m_filePath = filePath;
    setModified(false);

    // Watch for external changes
    if (!m_fileWatcher.files().isEmpty())
        m_fileWatcher.removePaths(m_fileWatcher.files());
    m_fileWatcher.addPath(filePath);

    renderNow();
    emit titleChanged(title());
    return true;
}

bool Document::save()
{
    if (m_filePath.isEmpty())
        return false;
    return saveAs(m_filePath);
}

bool Document::saveAs(const QString &filePath)
{
    // Temporarily stop watching to avoid self-triggering on our own write
    if (!m_fileWatcher.files().isEmpty())
        m_fileWatcher.removePaths(m_fileWatcher.files());

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        // Restore watcher if save failed and we had a previous path
        if (!m_filePath.isEmpty())
            m_fileWatcher.addPath(m_filePath);
        return false;
    }

    QString text = m_markdown;

    // Ensure trailing newline
    if (m_prefs->editorEnsuresNewlineAtEndOfFile() && !text.endsWith('\n'))
        text.append('\n');

    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out << text;
    file.close();

    const bool wasPlainText = isPlainText();
    m_filePath = filePath;
    m_fileWatcher.addPath(filePath);
    setModified(false);
    if (wasPlainText != isPlainText())
        renderNow();
    emit titleChanged(title());
    return true;
}

QString Document::fileName() const
{
    if (m_filePath.isEmpty())
        return tr("Untitled");
    return QFileInfo(m_filePath).fileName();
}

QString Document::title() const
{
    QString name = fileName();
    if (m_modified)
        name.prepend("* ");
    return name;
}

// ---------------------------------------------------------------------------
// Content
// ---------------------------------------------------------------------------
void Document::setMarkdown(const QString &text)
{
    if (m_markdown == text)
        return;
    m_markdown = text;
    setModified(true);
    renderLater();
}

// ---------------------------------------------------------------------------
// Rendering
// ---------------------------------------------------------------------------
void Document::renderLater()
{
    m_renderTimer.start();
}

bool Document::isPlainText() const
{
    return QFileInfo(m_filePath).suffix().compare(QStringLiteral("txt"), Qt::CaseInsensitive) == 0;
}

void Document::renderNow()
{
    m_renderer->setPlainText(isPlainText());
    m_renderTimer.stop();
    m_html = m_renderer->renderFullPage(m_markdown, fileName());
    emit htmlReady(m_html);
}

// ---------------------------------------------------------------------------
// File watching
// ---------------------------------------------------------------------------
void Document::onFileChanged(const QString &)
{
    if (!m_filePath.isEmpty() && QFileInfo::exists(m_filePath) &&
        !m_fileWatcher.files().contains(m_filePath)) {
        m_fileWatcher.addPath(m_filePath);
    }
    emit fileChangedExternally();
}

void Document::setModified(bool modified)
{
    if (m_modified == modified)
        return;
    m_modified = modified;
    emit modifiedChanged(modified);
}
