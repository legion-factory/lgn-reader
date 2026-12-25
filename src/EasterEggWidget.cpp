#include "EasterEggWidget.h"

#include <QColor>
#include <QDesktopServices>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSizePolicy>
#include <QUrl>
#include <QVBoxLayout>

namespace {

QPushButton *commandButton(const QString &text, QWidget *parent)
{
    auto *btn = new QPushButton(text, parent);
    btn->setObjectName(QStringLiteral("termCmd"));
    btn->setCursor(Qt::PointingHandCursor);
    btn->setFlat(true);
    btn->setFocusPolicy(Qt::NoFocus);
    return btn;
}

} // namespace

EasterEggWidget::EasterEggWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("easterEggRoot"));
    setAttribute(Qt::WA_StyledBackground, true);
    setAutoFillBackground(true);
    setStyleSheet(QStringLiteral(
        "#easterEggRoot { background-color: #001b24; }"
        "QFrame#wezWindow {"
        "  background-color: #002b36;"
        "  border: 1px solid #073642;"
        "  border-radius: 6px;"
        "}"
        "QWidget#wezTabs {"
        "  background-color: #073642;"
        "  border-top-left-radius: 6px;"
        "  border-top-right-radius: 6px;"
        "}"
        "QLabel#tabActive {"
        "  background-color: #002b36;"
        "  color: #93a1a1;"
        "  font-family: Consolas, 'Cascadia Mono', 'JetBrains Mono', monospace;"
        "  font-size: 11px;"
        "  padding: 4px 12px;"
        "}"
        "QLabel#tabIdle {"
        "  background-color: transparent;"
        "  color: #586e75;"
        "  font-family: Consolas, 'Cascadia Mono', 'JetBrains Mono', monospace;"
        "  font-size: 11px;"
        "  padding: 4px 10px;"
        "}"
        "QLabel#tabStatus {"
        "  color: #586e75;"
        "  font-family: Consolas, 'Cascadia Mono', 'JetBrains Mono', monospace;"
        "  font-size: 11px;"
        "  padding-right: 10px;"
        "}"
        "QLabel#termLine {"
        "  color: #839496;"
        "  font-family: Consolas, 'Cascadia Mono', 'JetBrains Mono', monospace;"
        "  font-size: 11pt;"
        "  background: transparent;"
        "}"
        "QPushButton#termCmd {"
        "  background-color: transparent;"
        "  color: #93a1a1;"
        "  border: none;"
        "  border-radius: 0px;"
        "  padding: 2px 6px;"
        "  text-align: left;"
        "  font-family: Consolas, 'Cascadia Mono', 'JetBrains Mono', monospace;"
        "  font-size: 11pt;"
        "}"
        "QPushButton#termCmd:hover {"
        "  background-color: #073642;"
        "  color: #eee8d5;"
        "}"
    ));

    auto *outer = new QVBoxLayout(this);
    outer->setAlignment(Qt::AlignCenter);
    outer->setContentsMargins(28, 28, 28, 28);

    auto *window = new QFrame(this);
    window->setObjectName(QStringLiteral("wezWindow"));
    window->setMinimumWidth(680);
    window->setMaximumWidth(760);
    window->setFixedWidth(720);
    window->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

    auto *shadow = new QGraphicsDropShadowEffect(window);
    shadow->setBlurRadius(28);
    shadow->setOffset(0, 8);
    shadow->setColor(QColor(QStringLiteral("#073642")));
    window->setGraphicsEffect(shadow);

    auto *winLayout = new QVBoxLayout(window);
    winLayout->setContentsMargins(0, 0, 0, 0);
    winLayout->setSpacing(0);

    auto *tabs = new QWidget(window);
    tabs->setObjectName(QStringLiteral("wezTabs"));
    tabs->setFixedHeight(28);
    auto *tabLayout = new QHBoxLayout(tabs);
    tabLayout->setContentsMargins(6, 0, 8, 0);
    tabLayout->setSpacing(2);

    auto *tab1 = new QLabel(QStringLiteral("1: lgn-reader"), tabs);
    tab1->setObjectName(QStringLiteral("tabActive"));
    auto *tab2 = new QLabel(QStringLiteral("2: agents"), tabs);
    tab2->setObjectName(QStringLiteral("tabIdle"));
    auto *tab3 = new QLabel(QStringLiteral("3: standby"), tabs);
    tab3->setObjectName(QStringLiteral("tabIdle"));
    auto *status = new QLabel(QStringLiteral("LEGION-FACTORY | ~/lgn-reader | Solarized Dark"), tabs);
    status->setObjectName(QStringLiteral("tabStatus"));

    tabLayout->addWidget(tab1);
    tabLayout->addWidget(tab2);
    tabLayout->addWidget(tab3);
    tabLayout->addStretch(1);
    tabLayout->addWidget(status);

    auto *body = new QWidget(window);
    body->setObjectName(QStringLiteral("wezBody"));
    auto *bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(16, 14, 16, 16);
    bodyLayout->setSpacing(2);
    bodyLayout->setAlignment(Qt::AlignLeft | Qt::AlignTop);

    auto makeLine = [&](const QString &html) {
        auto *label = new QLabel(html, body);
        label->setObjectName(QStringLiteral("termLine"));
        label->setTextFormat(Qt::RichText);
        label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        label->setTextInteractionFlags(Qt::NoTextInteraction);
        return label;
    };

    bodyLayout->addWidget(makeLine(
        QStringLiteral("<span style=\"color:#2aa198;\">~/legion-factory/lgn-reader</span>"
                       " <span style=\"color:#586e75;\">on</span>"
                       " <span style=\"color:#859900;\">main</span>"
                       " <span style=\"color:#b58900;\">[on watch]</span>")));
    bodyLayout->addWidget(makeLine(
        QStringLiteral("<span style=\"color:#859900;\">&gt;</span>"
                       " <span style=\"color:#93a1a1;\">lgn-status --panes</span>")));
    bodyLayout->addWidget(makeLine(
        QStringLiteral("<span style=\"color:#839496;\">editor: hidden&nbsp;&nbsp;|&nbsp;&nbsp;preview: hidden&nbsp;&nbsp;|&nbsp;&nbsp;file: safe in memory</span>")));
    bodyLayout->addWidget(makeLine(
        QStringLiteral("<span style=\"color:#839496;\">agents: Марк, Руна, Вега, Брокк, Мимир, Атлас — standing by</span>")));
    bodyLayout->addSpacing(10);
    bodyLayout->addWidget(makeLine(
        QStringLiteral("<span style=\"color:#2aa198;\">~/legion-factory/lgn-reader</span>"
                       " <span style=\"color:#586e75;\">on</span>"
                       " <span style=\"color:#859900;\">main</span>"
                       " <span style=\"color:#b58900;\">[on watch]</span>")));

    m_btnEditor = commandButton(QString(), body);
    m_btnPreview = commandButton(QString(), body);
    m_btnBoth = commandButton(QString(), body);
    m_btnOpen = commandButton(QStringLiteral("> open https://legion-factory.dev"), body);

    connect(m_btnEditor, &QPushButton::clicked, this, &EasterEggWidget::restoreEditorRequested);
    connect(m_btnPreview, &QPushButton::clicked, this, &EasterEggWidget::restorePreviewRequested);
    connect(m_btnBoth, &QPushButton::clicked, this, &EasterEggWidget::restoreBothRequested);
    connect(m_btnOpen, &QPushButton::clicked, this, []() {
        QDesktopServices::openUrl(QUrl(QStringLiteral("https://legion-factory.dev")));
    });

    bodyLayout->addWidget(m_btnEditor);
    bodyLayout->addWidget(m_btnPreview);
    bodyLayout->addWidget(m_btnBoth);
    bodyLayout->addWidget(m_btnOpen);
    bodyLayout->addSpacing(8);

    m_prompt = new QLabel(body);
    m_prompt->setObjectName(QStringLiteral("termLine"));
    m_prompt->setTextFormat(Qt::RichText);
    m_prompt->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    bodyLayout->addWidget(m_prompt);

    winLayout->addWidget(tabs);
    winLayout->addWidget(body, 1);
    outer->addWidget(window);

    updateShortcuts(QStringLiteral("Ctrl+Shift+E"), QStringLiteral("Ctrl+Shift+P"), QStringLiteral("F1"));
}

void EasterEggWidget::updateShortcuts(const QString &toggleEditorKey,
                                      const QString &togglePreviewKey,
                                      const QString &showShortcutsKey)
{
    const QString ed = toggleEditorKey.isEmpty() ? tr("(unbound)") : toggleEditorKey;
    const QString pv = togglePreviewKey.isEmpty() ? tr("(unbound)") : togglePreviewKey;
    Q_UNUSED(showShortcutsKey);

    m_btnEditor->setText(QStringLiteral("> restore --editor    (%1)").arg(ed));
    m_btnPreview->setText(QStringLiteral("> restore --preview   (%1)").arg(pv));
    m_btnBoth->setText(QStringLiteral("> restore --all       (%1 / %2)").arg(ed, pv));

    m_prompt->setText(
        QStringLiteral("<span style=\"color:#2aa198;\">~/legion-factory/lgn-reader</span>"
                       " <span style=\"color:#586e75;\">on</span>"
                       " <span style=\"color:#859900;\">main</span>"
                       " <span style=\"color:#b58900;\">[on watch]</span><br>"
                       "<span style=\"color:#859900;\">&gt;</span> "
                       "<span style=\"color:#b58900;\">&#9608;</span>"));
}

