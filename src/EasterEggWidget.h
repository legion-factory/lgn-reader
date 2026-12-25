#pragma once

#include <QWidget>

class QLabel;

/// Cyberpunk terminal screen shown when both editor and preview panes are hidden.
class EasterEggWidget : public QWidget
{
    Q_OBJECT

public:
    explicit EasterEggWidget(QWidget *parent = nullptr);

    void updateShortcuts(const QString &toggleEditorKey,
                         const QString &togglePreviewKey,
                         const QString &showShortcutsKey);

signals:
    void restoreEditorRequested();
    void restorePreviewRequested();
    void restoreBothRequested();

private:
    QLabel *m_shortcutsHint = nullptr;
    QLabel *m_terminal = nullptr;
};
