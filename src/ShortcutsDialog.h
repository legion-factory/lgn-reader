#pragma once

#include <QDialog>

class Preferences;

/// Lightweight hotkey cheat-sheet overlay (opens with F1, closes with Esc).
class ShortcutsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ShortcutsDialog(Preferences *prefs, QWidget *parent = nullptr);
};
