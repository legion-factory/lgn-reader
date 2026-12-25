#include "EasterEggWidget.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

EasterEggWidget::EasterEggWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("easterEggRoot"));
    setStyleSheet(QStringLiteral(
        "#easterEggRoot { background-color: #002b36; }"
        "QFrame#terminalCard {"
        "  background-color: #073642;"
        "  border: 1px solid #2aa198;"
        "  border-radius: 8px;"
        "}"
        "QLabel#banner {"
        "  color: #2aa198;"
        "  font-family: Consolas, 'Cascadia Mono', monospace;"
        "  font-size: 13px;"
        "  font-weight: bold;"
        "}"
        "QLabel#terminal {"
        "  color: #93a1a1;"
        "  font-family: Consolas, 'Cascadia Mono', monospace;"
        "  font-size: 13px;"
        "}"
        "QLabel#hint {"
        "  color: #b58900;"
        "  font-family: Consolas, 'Cascadia Mono', monospace;"
        "  font-size: 12px;"
        "}"
        "QPushButton {"
        "  background-color: #002b36;"
        "  color: #2aa198;"
        "  border: 1px solid #268bd2;"
        "  border-radius: 4px;"
        "  padding: 6px 12px;"
        "  font-family: Consolas, 'Cascadia Mono', monospace;"
        "  font-size: 12px;"
        "  text-align: left;"
        "}"
        "QPushButton:hover {"
        "  background-color: #0c4655;"
        "  border-color: #2aa198;"
        "  color: #eee8d5;"
        "}"
        "QLabel#footerLink {"
        "  color: #586e75;"
        "  font-family: Consolas, 'Cascadia Mono', monospace;"
        "  font-size: 11px;"
        "}"
    ));

    auto *outer = new QVBoxLayout(this);
    outer->setAlignment(Qt::AlignCenter);
    outer->setContentsMargins(32, 32, 32, 32);

    auto *card = new QFrame(this);
    card->setObjectName(QStringLiteral("terminalCard"));
    card->setMaximumWidth(680);

    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(24, 20, 24, 18);
    cardLayout->setSpacing(10);

    auto *banner = new QLabel(QStringLiteral("[ LEGION_FACTORY // SIGNAL_OFFLINE ]"), card);
    banner->setObjectName(QStringLiteral("banner"));

    m_terminal = new QLabel(card);
    m_terminal->setObjectName(QStringLiteral("terminal"));
    m_terminal->setTextFormat(Qt::PlainText);
    m_terminal->setWordWrap(true);

    m_shortcutsHint = new QLabel(card);
    m_shortcutsHint->setObjectName(QStringLiteral("hint"));
    m_shortcutsHint->setWordWrap(true);

    auto *btnCol = new QVBoxLayout;
    btnCol->setSpacing(6);

    auto *btnEditor = new QPushButton(QStringLiteral("> restore --editor"), card);
    auto *btnPreview = new QPushButton(QStringLiteral("> restore --preview"), card);
    auto *btnBoth = new QPushButton(QStringLiteral("> restore --all"), card);

    connect(btnEditor, &QPushButton::clicked, this, &EasterEggWidget::restoreEditorRequested);
    connect(btnPreview, &QPushButton::clicked, this, &EasterEggWidget::restorePreviewRequested);
    connect(btnBoth, &QPushButton::clicked, this, &EasterEggWidget::restoreBothRequested);

    btnCol->addWidget(btnEditor);
    btnCol->addWidget(btnPreview);
    btnCol->addWidget(btnBoth);

    auto *footer = new QLabel(
        QStringLiteral("LgnReader by Legion Factory  |  "
                       "<a style=\"color:#2aa198; text-decoration:none;\" "
                       "href=\"https://legion-factory.dev\">legion-factory.dev</a>"),
        card);
    footer->setObjectName(QStringLiteral("footerLink"));
    footer->setOpenExternalLinks(true);

    cardLayout->addWidget(banner);
    cardLayout->addWidget(m_terminal);
    cardLayout->addWidget(m_shortcutsHint);
    cardLayout->addLayout(btnCol);
    cardLayout->addSpacing(4);
    cardLayout->addWidget(footer);

    outer->addWidget(card);

    updateShortcuts(QStringLiteral("Ctrl+Shift+E"), QStringLiteral("Ctrl+Shift+P"), QStringLiteral("F1"));
}

void EasterEggWidget::updateShortcuts(const QString &toggleEditorKey,
                                      const QString &togglePreviewKey,
                                      const QString &showShortcutsKey)
{
    QString ed = toggleEditorKey.isEmpty() ? tr("(unbound)") : toggleEditorKey;
    QString pv = togglePreviewKey.isEmpty() ? tr("(unbound)") : togglePreviewKey;
    QString sh = showShortcutsKey.isEmpty() ? tr("(unbound)") : showShortcutsKey;

    m_terminal->setText(
        QStringLiteral("legion@lgn-reader:~$ status\n"
                       "viewports: detached\n"
                       "agents: on watch\n"
                       "markdown: safe in memory\n"
                       "\n"
                       "legion@lgn-reader:~$ _"));

    m_shortcutsHint->setText(
        tr("restore editor: %1    restore preview: %2    shortcuts: %3")
            .arg(ed, pv, sh));
}
