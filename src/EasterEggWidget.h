#pragma once

#include <QWidget>

class QLabel;
class QPushButton;

/// WezTerm-style terminal shown when both editor and preview panes are hidden.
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
    QPushButton *m_btnEditor = nullptr;
    QPushButton *m_btnPreview = nullptr;
    QPushButton *m_btnBoth = nullptr;
    QPushButton *m_btnOpen = nullptr;
    QLabel *m_prompt = nullptr;
};
