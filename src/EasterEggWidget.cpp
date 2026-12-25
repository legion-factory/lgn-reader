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
        "  border-radius: 10px;"
        "}"
        "QLabel#banner {"
        "  color: #2aa198;"
        "  font-family: Consolas, 'Cascadia Mono', monospace;"
        "  font-size: 15px;"
        "  font-weight: bold;"
        "  letter-spacing: 1px;"
        "}"
        "QLabel#lore {"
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
        "  color: #eee8d5;"
        "  border: 1px solid #268bd2;"
        "  border-radius: 6px;"
        "  padding: 8px 16px;"
        "  font-family: Consolas, 'Cascadia Mono', monospace;"
        "  font-size: 12px;"
        "}"
        "QPushButton:hover {"
        "  background-color: #0c4655;"
        "  border-color: #2aa198;"
        "  color: #ffffff;"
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
    card->setMaximumWidth(640);

    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(28, 26, 28, 22);
    cardLayout->setSpacing(14);

    auto *banner = new QLabel(QStringLiteral("[ LEGION_FACTORY // SIGNAL_OFFLINE ]"), card);
    banner->setObjectName(QStringLiteral("banner"));
    banner->setAlignment(Qt::AlignCenter);

    auto *lore = new QLabel(
        tr("All viewports detached. The agents are still on watch\n"
           "and your Markdown is safe in memory.\n\n"
           "> status: standing by for human input_"),
        card);
    lore->setObjectName(QStringLiteral("lore"));
    lore->setAlignment(Qt::AlignCenter);
    lore->setWordWrap(true);

    m_shortcutsHint = new QLabel(card);
    m_shortcutsHint->setObjectName(QStringLiteral("hint"));
    m_shortcutsHint->setAlignment(Qt::AlignCenter);
    m_shortcutsHint->setWordWrap(true);

    auto *btnRow = new QHBoxLayout;
    btnRow->setSpacing(10);
    btnRow->setAlignment(Qt::AlignCenter);

    auto *btnEditor = new QPushButton(tr("Restore Editor"), card);
    auto *btnPreview = new QPushButton(tr("Restore Preview"), card);
    auto *btnBoth = new QPushButton(tr("Restore Both"), card);

    connect(btnEditor, &QPushButton::clicked, this, &EasterEggWidget::restoreEditorRequested);
    connect(btnPreview, &QPushButton::clicked, this, &EasterEggWidget::restorePreviewRequested);
    connect(btnBoth, &QPushButton::clicked, this, &EasterEggWidget::restoreBothRequested);

    btnRow->addWidget(btnEditor);
    btnRow->addWidget(btnPreview);
    btnRow->addWidget(btnBoth);

    auto *footer = new QLabel(
        QStringLiteral("LgnReader by Legion Factory  |  "
                       "<a style=\"color:#2aa198; text-decoration:none;\" "
                       "href=\"https://legion-factory.dev\">legion-factory.dev</a>"),
        card);
    footer->setObjectName(QStringLiteral("footerLink"));
    footer->setAlignment(Qt::AlignCenter);
    footer->setOpenExternalLinks(true);

    cardLayout->addWidget(banner);
    cardLayout->addWidget(lore);
    cardLayout->addWidget(m_shortcutsHint);
    cardLayout->addLayout(btnRow);
    cardLayout->addSpacing(6);
    cardLayout->addWidget(footer);

    outer->addWidget(card);

    updateShortcuts(QStringLiteral("Alt+E"), QStringLiteral("Alt+P"), QStringLiteral("F1"));
}

void EasterEggWidget::updateShortcuts(const QString &toggleEditorKey,
                                      const QString &togglePreviewKey,
                                      const QString &showShortcutsKey)
{
    QString ed = toggleEditorKey.isEmpty() ? tr("(unbound)") : toggleEditorKey;
    QString pv = togglePreviewKey.isEmpty() ? tr("(unbound)") : togglePreviewKey;
    QString sh = showShortcutsKey.isEmpty() ? tr("(unbound)") : showShortcutsKey;

    m_shortcutsHint->setText(
        tr("Toggle Editor: %1   |   Toggle Preview: %2   |   Shortcuts: %3")
            .arg(ed, pv, sh));
}
