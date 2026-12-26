#include "EasterEggWidget.h"

#include <QColor>
#include <QDesktopServices>
#include <QFile>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QRandomGenerator>
#include <QResizeEvent>
#include <QShowEvent>
#include <QSizePolicy>
#include <QSvgRenderer>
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

QColor blendColor(const QColor &a, const QColor &b, qreal ratioA)
{
    const qreal rb = 1.0 - ratioA;
    return QColor::fromRgbF(
        a.redF() * ratioA + b.redF() * rb,
        a.greenF() * ratioA + b.greenF() * rb,
        a.blueF() * ratioA + b.blueF() * rb);
}

QColor formatColorOr(const EditorTheme &theme, const QString &key, const QColor &fallback)
{
    auto it = theme.formats.constFind(key);
    if (it != theme.formats.constEnd()) {
        QColor c = it->foreground().color();
        if (c.isValid() && c.alpha() > 0)
            return c;
    }
    return fallback;
}

} // namespace

// Transparent overlay rendering the monochrome blueprint robo-octopus SVG
// climbing out of the bottom-right corner of the terminal card.
class EasterEggWidget::MascotOverlay : public QWidget
{
public:
    explicit MascotOverlay(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_NoSystemBackground, true);
        setAttribute(Qt::WA_TranslucentBackground, true);
        setFocusPolicy(Qt::NoFocus);

        QFile f(QStringLiteral(":/icons/easter-egg-octopus.svg"));
        if (f.open(QIODevice::ReadOnly))
            m_svgTemplate = f.readAll();
    }

    void setStyle(const QColor &color, qreal opacity)
    {
        m_opacity = opacity;
        if (!m_svgTemplate.isEmpty()) {
            QByteArray colored = m_svgTemplate;
            colored.replace("currentColor", color.name(QColor::HexRgb).toUtf8());
            m_renderer.load(colored);
        }
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        if (!m_renderer.isValid())
            return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        p.setOpacity(m_opacity);
        m_renderer.render(&p, rect());
    }

private:
    QByteArray m_svgTemplate;
    QSvgRenderer m_renderer;
    qreal m_opacity = 0.17;
};

EasterEggWidget::EasterEggWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("easterEggRoot"));
    setAttribute(Qt::WA_StyledBackground, true);
    setAutoFillBackground(true);

    auto *outer = new QVBoxLayout(this);
    outer->setAlignment(Qt::AlignCenter);
    outer->setContentsMargins(28, 28, 28, 28);

    m_window = new QFrame(this);
    m_window->setObjectName(QStringLiteral("wezWindow"));
    m_window->setFixedWidth(720);
    m_window->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

    m_shadow = new QGraphicsDropShadowEffect(m_window);
    m_shadow->setBlurRadius(28);
    m_shadow->setOffset(0, 8);
    m_shadow->setColor(QColor(0, 0, 0, 90));
    m_window->setGraphicsEffect(m_shadow);

    auto *winLayout = new QVBoxLayout(m_window);
    winLayout->setContentsMargins(0, 0, 0, 0);
    winLayout->setSpacing(0);

    // WezTerm-style tab bar
    auto *tabBar = new QWidget(m_window);
    tabBar->setObjectName(QStringLiteral("wezTabs"));
    auto *tabLayout = new QHBoxLayout(tabBar);
    tabLayout->setContentsMargins(0, 0, 0, 0);
    tabLayout->setSpacing(0);

    auto *tab1 = new QLabel(QStringLiteral("1: lgn-reader"), tabBar);
    tab1->setObjectName(QStringLiteral("tabActive"));
    auto *tab2 = new QLabel(QStringLiteral("2: agents"), tabBar);
    tab2->setObjectName(QStringLiteral("tabIdle"));
    auto *tab3 = new QLabel(QStringLiteral("3: standby"), tabBar);
    tab3->setObjectName(QStringLiteral("tabIdle"));

    m_tabStatus = new QLabel(QStringLiteral("LEGION-FACTORY  │  ~/lgn-reader  │  Solarized (Dark)+"), tabBar);
    m_tabStatus->setObjectName(QStringLiteral("tabStatus"));

    tabLayout->addWidget(tab1);
    tabLayout->addWidget(tab2);
    tabLayout->addWidget(tab3);
    tabLayout->addStretch();
    tabLayout->addWidget(m_tabStatus);
    winLayout->addWidget(tabBar);

    // Terminal body
    auto *body = new QWidget(m_window);
    auto *bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(20, 16, 20, 20);
    bodyLayout->setSpacing(4);

    m_prompt1 = new QLabel(body);
    m_prompt1->setObjectName(QStringLiteral("termLine"));
    m_prompt1->setTextFormat(Qt::RichText);

    auto *out1 = new QLabel(
        QStringLiteral("editor: hidden  │  preview: hidden  │  file: safe in memory"), body);
    out1->setObjectName(QStringLiteral("termLine"));

    auto *out2 = new QLabel(
        QStringLiteral("agents: Марк, Руна, Вега, Брокк, Мимир, Атлас — standing by"), body);
    out2->setObjectName(QStringLiteral("termLine"));

    bodyLayout->addWidget(m_prompt1);
    bodyLayout->addWidget(out1);
    bodyLayout->addWidget(out2);
    bodyLayout->addSpacing(8);

    m_prompt2 = new QLabel(body);
    m_prompt2->setObjectName(QStringLiteral("termLine"));
    m_prompt2->setTextFormat(Qt::RichText);
    bodyLayout->addWidget(m_prompt2);

    m_btnEditor  = commandButton(QStringLiteral("  > restore --editor   (Ctrl+Shift+E)"), body);
    m_btnPreview = commandButton(QStringLiteral("  > restore --preview  (Ctrl+Shift+P)"), body);
    m_btnBoth    = commandButton(QStringLiteral("  > restore --all      (Ctrl+Shift+E / Ctrl+Shift+P)"), body);
    m_btnOpen    = commandButton(QStringLiteral("  > open https://legion-factory.dev"), body);

    bodyLayout->addWidget(m_btnEditor);
    bodyLayout->addWidget(m_btnPreview);
    bodyLayout->addWidget(m_btnBoth);
    bodyLayout->addWidget(m_btnOpen);
    bodyLayout->addSpacing(8);

    auto *cursorRow = new QHBoxLayout();
    cursorRow->setContentsMargins(0, 0, 0, 0);
    cursorRow->setSpacing(0);

    m_prompt3 = new QLabel(body);
    m_prompt3->setObjectName(QStringLiteral("termLine"));
    m_prompt3->setTextFormat(Qt::RichText);

    m_cursorBlock = new QLabel(QStringLiteral("█"), body);
    m_cursorBlock->setObjectName(QStringLiteral("termCursor"));

    cursorRow->addWidget(m_prompt3);
    cursorRow->addWidget(m_cursorBlock);
    cursorRow->addStretch();
    bodyLayout->addLayout(cursorRow);

    winLayout->addWidget(body);
    outer->addWidget(m_window);

    // Mascot overlay sits above m_window so its blueprint hooks wrap cleanly
    // around the bottom-right border without ever blocking mouse clicks.
    m_mascotOverlay = new MascotOverlay(this);
    m_mascotOverlay->hide();

    connect(m_btnEditor,  &QPushButton::clicked, this, &EasterEggWidget::restoreEditorRequested);
    connect(m_btnPreview, &QPushButton::clicked, this, &EasterEggWidget::restorePreviewRequested);
    connect(m_btnBoth,    &QPushButton::clicked, this, &EasterEggWidget::restoreBothRequested);
    connect(m_btnOpen,    &QPushButton::clicked, this, []() {
        QDesktopServices::openUrl(QUrl(QStringLiteral("https://legion-factory.dev")));
    });

    // Apply default Solarized Dark-like theme until MainWindow pushes the active EditorTheme.
    EditorTheme fallback;
    fallback.background = QColor(0x00, 0x2b, 0x36);
    fallback.foreground = QColor(0x83, 0x94, 0x96);
    fallback.caret = QColor(0xb5, 0x89, 0x00);
    applyTheme(fallback, m_themeName);
}

void EasterEggWidget::updateShortcuts(const QString &toggleEditorKey,
                                      const QString &togglePreviewKey,
                                      const QString &)
{
    m_btnEditor->setText(
        QStringLiteral("  > restore --editor   (%1)").arg(toggleEditorKey));
    m_btnPreview->setText(
        QStringLiteral("  > restore --preview  (%1)").arg(togglePreviewKey));
    m_btnBoth->setText(
        QStringLiteral("  > restore --all      (%1 / %2)").arg(toggleEditorKey, togglePreviewKey));
}

void EasterEggWidget::applyTheme(const EditorTheme &theme, const QString &themeName)
{
    m_themeName = themeName.isEmpty() ? QStringLiteral("Custom") : themeName;

    const QColor bg = theme.background.isValid() ? theme.background : QColor(0x00, 0x2b, 0x36);
    const QColor fg = theme.foreground.isValid() ? theme.foreground : QColor(0x83, 0x94, 0x96);
    const bool isDark = bg.lightnessF() < 0.5;

    const QColor outerBg = isDark ? bg.darker(138) : bg.darker(106);
    const QColor cardBg = bg;
    const QColor tabBg = isDark ? bg.lighter(124) : bg.darker(108);
    const QColor border = isDark ? bg.lighter(140) : bg.darker(118);
    const QColor fgMuted = blendColor(fg, bg, 0.62);
    const QColor fgBright = isDark ? fg.lighter(128) : fg.darker(130);
    const QColor hoverBg = tabBg;

    m_promptPathColor   = formatColorOr(theme, QStringLiteral("LINK"),
                          formatColorOr(theme, QStringLiteral("H1"),
                          isDark ? QColor(0x26, 0x8b, 0xd2) : QColor(0x26, 0x8b, 0xd2)));
    m_promptBranchColor = formatColorOr(theme, QStringLiteral("CODE"),
                          formatColorOr(theme, QStringLiteral("EMPH"),
                          isDark ? QColor(0x2a, 0xa1, 0x98) : QColor(0x2a, 0xa1, 0x98)));
    m_promptWatchColor  = theme.caret.isValid() ? theme.caret : QColor(0xb5, 0x89, 0x00);
    m_promptArrowColor  = formatColorOr(theme, QStringLiteral("STRONG"),
                          isDark ? QColor(0x85, 0x99, 0x00) : QColor(0x58, 0x6e, 0x00));
    m_promptMutedColor  = fgMuted;
    m_cursorColor       = theme.caret.isValid() ? theme.caret : fgBright;

    // Mascot color: subtle muted foreground/accent blended with theme
    m_mascotColor = blendColor(fgBright, m_promptBranchColor, 0.72);
    m_mascotOpacity = isDark ? 0.17 : 0.20;

    if (m_tabStatus) {
        m_tabStatus->setText(
            QStringLiteral("LEGION-FACTORY  │  ~/lgn-reader  │  %1").arg(m_themeName));
    }

    if (m_shadow) {
        m_shadow->setColor(isDark ? QColor(0, 0, 0, 120) : QColor(0, 0, 0, 45));
    }

    setStyleSheet(QStringLiteral(
        "#easterEggRoot { background-color: %1; }"
        "QFrame#wezWindow {"
        "  background-color: %2;"
        "  border: 1px solid %3;"
        "  border-radius: 6px;"
        "}"
        "QWidget#wezTabs {"
        "  background-color: %4;"
        "  border-top-left-radius: 6px;"
        "  border-top-right-radius: 6px;"
        "}"
        "QLabel#tabActive {"
        "  background-color: %2;"
        "  color: %5;"
        "  font-family: Consolas, 'Cascadia Mono', 'JetBrains Mono', monospace;"
        "  font-size: 11px;"
        "  padding: 4px 12px;"
        "}"
        "QLabel#tabIdle {"
        "  background-color: transparent;"
        "  color: %6;"
        "  font-family: Consolas, 'Cascadia Mono', 'JetBrains Mono', monospace;"
        "  font-size: 11px;"
        "  padding: 4px 10px;"
        "}"
        "QLabel#tabStatus {"
        "  color: %6;"
        "  font-family: Consolas, 'Cascadia Mono', 'JetBrains Mono', monospace;"
        "  font-size: 11px;"
        "  padding-right: 10px;"
        "}"
        "QLabel#termLine {"
        "  color: %7;"
        "  font-family: Consolas, 'Cascadia Mono', 'JetBrains Mono', monospace;"
        "  font-size: 11pt;"
        "  background: transparent;"
        "}"
        "QLabel#termCursor {"
        "  color: %8;"
        "  font-family: Consolas, 'Cascadia Mono', 'JetBrains Mono', monospace;"
        "  font-size: 11pt;"
        "  background: transparent;"
        "}"
        "QPushButton#termCmd {"
        "  background-color: transparent;"
        "  color: %5;"
        "  border: none;"
        "  border-radius: 2px;"
        "  padding: 2px 6px;"
        "  text-align: left;"
        "  font-family: Consolas, 'Cascadia Mono', 'JetBrains Mono', monospace;"
        "  font-size: 11pt;"
        "}"
        "QPushButton#termCmd:hover {"
        "  background-color: %9;"
        "  color: %10;"
        "}"
    ).arg(
        outerBg.name(),
        cardBg.name(),
        border.name(),
        tabBg.name(),
        blendColor(fgBright, fg, 0.5).name(),
        fgMuted.name(),
        fg.name(),
        m_cursorColor.name(),
        hoverBg.name(),
        fgBright.name()
    ));

    rebuildPromptHtml();

    if (m_mascotOverlay)
        m_mascotOverlay->setStyle(m_mascotColor, m_mascotOpacity);
}

void EasterEggWidget::rebuildPromptHtml()
{
    const QString basePrompt = QStringLiteral(
        "<span style='color:%1;'>~/legion-factory/lgn-reader</span> "
        "<span style='color:%2;'>on</span> "
        "<span style='color:%3;'>main</span> "
        "<span style='color:%4;'>[on watch]</span>")
        .arg(m_promptPathColor.name(),
             m_promptMutedColor.name(),
             m_promptBranchColor.name(),
             m_promptWatchColor.name());

    if (m_prompt1) {
        m_prompt1->setText(
            basePrompt +
            QStringLiteral("<br><span style='color:%1;'>❯</span> lgn-status --panes")
                .arg(m_promptArrowColor.name()));
    }
    if (m_prompt2)
        m_prompt2->setText(basePrompt);
    if (m_prompt3) {
        m_prompt3->setText(
            basePrompt +
            QStringLiteral("<br><span style='color:%1;'>❯</span> ")
                .arg(m_promptArrowColor.name()));
    }
}

void EasterEggWidget::prepareForShow(const QString &mascotMode)
{
    const QString mode = mascotMode.trimmed().toLower();
    if (mode == QStringLiteral("always")) {
        m_mascotVisible = true;
    } else if (mode == QStringLiteral("never")) {
        m_mascotVisible = false;
    } else {
        // "auto": ~45% chance on each entry so it feels like a genuine surprise
        m_mascotVisible = QRandomGenerator::global()->bounded(100) < 45;
    }

    if (m_mascotOverlay) {
        m_mascotOverlay->setVisible(m_mascotVisible);
        if (m_mascotVisible) {
            positionMascotOverlay();
            m_mascotOverlay->raise();
        }
    }
}

void EasterEggWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    positionMascotOverlay();
}

void EasterEggWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    positionMascotOverlay();
}

void EasterEggWidget::positionMascotOverlay()
{
    if (!m_mascotOverlay || !m_window)
        return;

    const QRect card = m_window->geometry();
    if (card.width() <= 0 || card.height() <= 0)
        return;

    // SVG viewBox is 360x300; bottom border aligns at y = 264/300 (88%),
    // right border aligns at x = 324/360 (90%) so the blueprint hooks wrap
    // slightly past the bottom-right corner of the terminal card.
    const int w = 288;
    const int h = 240;
    const int x = card.right() - static_cast<int>(w * 0.90) + 1;
    const int y = card.bottom() - static_cast<int>(h * 0.88) + 1;
    m_mascotOverlay->setGeometry(x, y, w, h);
    m_mascotOverlay->raise();
}
