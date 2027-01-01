#include "ShortcutsDialog.h"
#include "Preferences.h"

#include <QDialogButtonBox>
#include <QHeaderView>
#include <QKeySequence>
#include <QLabel>
#include <QTableWidget>
#include <QVBoxLayout>

ShortcutsDialog::ShortcutsDialog(Preferences *prefs, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Keyboard Shortcuts — LgnReader"));
    setMinimumSize(460, 420);

    auto *layout = new QVBoxLayout(this);
    layout->setSpacing(10);

    auto *intro = new QLabel(
        tr("Active shortcuts (customizable in Preferences → Shortcuts or settings.ini). Press Esc to close."),
        this);
    intro->setWordWrap(true);
    layout->addWidget(intro);

    struct Row { QString action; QString shortcut; };
    const QList<Row> rows = {
        {tr("Toggle Editor Pane"),          prefs->shortcutToggleEditor()},
        {tr("Toggle Preview Pane"),         prefs->shortcutTogglePreview()},
        {tr("Copy Context for AI"),         prefs->shortcutCopyForAi()},
        {tr("Paste from System Clipboard"), prefs->shortcutPaste().isEmpty() ? QStringLiteral("Shift+Insert") : prefs->shortcutPaste() + QStringLiteral(" / Shift+Insert")},
        {tr("Show Keyboard Shortcuts"),     prefs->shortcutShowShortcuts()},
        {tr("Toggle Minimal UI"),           prefs->shortcutToggleMinimalUi()},
        {tr("Toggle Day / Night Theme"),    prefs->shortcutToggleDayNight()},
        {tr("Format Markdown Table"),       prefs->shortcutFormatTable()},
        {tr("Format All Markdown Tables"),  tr("(via Edit menu / context menu)")},
        {tr("New Document"),                QKeySequence(QKeySequence::New).toString(QKeySequence::NativeText)},
        {tr("Open File"),                   QKeySequence(QKeySequence::Open).toString(QKeySequence::NativeText)},
        {tr("Save File (works in Vim)"),    QKeySequence(QKeySequence::Save).toString(QKeySequence::NativeText)},
        {tr("Find & Replace"),              QKeySequence(QKeySequence::Find).toString(QKeySequence::NativeText)},
        {tr("Bold / Italic"),               QStringLiteral("Ctrl+B / Ctrl+I")},
        {tr("Headings H1–H6"),              QStringLiteral("Ctrl+1 .. Ctrl+6")},
        {tr("Insert Link / Image"),         QStringLiteral("Ctrl+L / Ctrl+Shift+I")},
        {tr("Preferences"),                 QStringLiteral("Ctrl+,")},
    };

    auto *table = new QTableWidget(rows.size(), 2, this);
    table->setHorizontalHeaderLabels({tr("Action"), tr("Shortcut")});
    table->verticalHeader()->setVisible(false);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionMode(QAbstractItemView::NoSelection);
    table->horizontalHeader()->setStretchLastSection(true);
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);

    for (int i = 0; i < rows.size(); ++i) {
        auto *actItem = new QTableWidgetItem(rows[i].action);
        QString keyText = rows[i].shortcut.isEmpty() ? tr("(unbound)") : rows[i].shortcut;
        auto *keyItem = new QTableWidgetItem(keyText);
        keyItem->setTextAlignment(Qt::AlignCenter);
        table->setItem(i, 0, actItem);
        table->setItem(i, 1, keyItem);
    }

    layout->addWidget(table);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}
