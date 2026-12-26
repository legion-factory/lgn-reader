#pragma once

#include "ThemeParser.h"

#include <QByteArray>
#include <QColor>
#include <QWidget>

class QFrame;
class QGraphicsDropShadowEffect;
class QLabel;
class QPushButton;

/// WezTerm-style terminal shown when both editor and preview panes are hidden.
/// Dynamically inherits colors from the active EditorTheme and occasionally
/// reveals the approved monochrome blueprint robo-octopus mascot perched on
/// the bottom-right corner of the terminal card.
class EasterEggWidget : public QWidget
{
    Q_OBJECT

public:
    explicit EasterEggWidget(QWidget *parent = nullptr);

    void updateShortcuts(const QString &toggleEditorKey,
                         const QString &togglePreviewKey,
                         const QString &showShortcutsKey);

    void applyTheme(const EditorTheme &theme, const QString &themeName);

    /// Decide whether the robo-octopus mascot is shown on this entry.
    /// mode: "auto" (~45% chance), "always", or "never".
    void prepareForShow(const QString &mascotMode);

    bool isMascotVisible() const { return m_mascotVisible; }
    QColor currentAccentColor() const { return m_mascotColor; }

signals:
    void restoreEditorRequested();
    void restorePreviewRequested();
    void restoreBothRequested();

protected:
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    class MascotOverlay;

    void positionMascotOverlay();
    void rebuildPromptHtml();

    QFrame *m_window = nullptr;
    QGraphicsDropShadowEffect *m_shadow = nullptr;
    QLabel *m_tabStatus = nullptr;
    QLabel *m_prompt1 = nullptr;
    QLabel *m_prompt2 = nullptr;
    QLabel *m_prompt3 = nullptr;
    QLabel *m_cursorBlock = nullptr;
    QPushButton *m_btnEditor = nullptr;
    QPushButton *m_btnPreview = nullptr;
    QPushButton *m_btnBoth = nullptr;
    QPushButton *m_btnOpen = nullptr;
    MascotOverlay *m_mascotOverlay = nullptr;

    QString m_themeName = QStringLiteral("Solarized (Dark)+");
    QColor m_promptPathColor{0x26, 0x8b, 0xd2};
    QColor m_promptMutedColor{0x58, 0x6e, 0x75};
    QColor m_promptBranchColor{0x2a, 0xa1, 0x98};
    QColor m_promptWatchColor{0xb5, 0x89, 0x00};
    QColor m_promptArrowColor{0x85, 0x99, 0x00};
    QColor m_cursorColor{0xb5, 0x89, 0x00};
    QColor m_mascotColor{0x93, 0xa1, 0xa1};
    qreal m_mascotOpacity = 0.17;
    bool m_mascotVisible = false;
};
