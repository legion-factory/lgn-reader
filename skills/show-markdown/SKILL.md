---
name: show-markdown
description: Open Markdown documents, reports, or specs for the human in LgnReader at the right view mode and line number. Use whenever you generate or update a .md file that the user should read or review.
---

# Show Markdown in LgnReader

Use **LgnReader** to present Markdown files cleanly to the user on Windows instead of dumping walls of raw Markdown into the terminal.

## When to use
- You generated a report, plan, audit, or specification as a `.md` file and want the user to read it.
- You want to point the user to a specific section or line number in an existing `.md` file.
- You are iteratively updating a `.md` file while the user reads it (LgnReader silently auto-reloads on disk edits).

## Commands

### Open a report for reading (preview only)
```powershell
Start-Process LgnReader.exe -ArgumentList @("C:\path\to\report.md", "--mode", "preview")
```

### Open a spec for collaborative editing (split view) at a specific line
```powershell
Start-Process LgnReader.exe -ArgumentList @("C:\path\to\spec.md:42", "--mode", "split")
```

### Open raw Markdown source only at a specific line
```powershell
Start-Process LgnReader.exe -ArgumentList @("C:\path\to\notes.md", "--line", "15", "--mode", "editor")
```

## Tips for Agents
- **Silent Auto-Reload:** If the user already has the file open in LgnReader with no unsaved edits, simply write your updates to disk — LgnReader will silently reload the file and preserve the user's scroll position.
- **Receiving feedback:** Remind the user they can highlight any passage (in either the editor or preview) and press `Ctrl+Shift+C` (**Copy Context for AI**) to paste the exact file path, line numbers, and Markdown quote back into chat.
- **Customizing on request:** If the user asks to tweak colors, font size, or shortcuts, edit `settings.ini` or drop custom files into `themes/editor/` and `themes/preview/`, then validate with `LgnReader.exe --check-config`.

### Open a clean reading window (no menus)
```powershell
Start-Process LgnReader.exe -ArgumentList @("C:\path\to\report.md", "--mode", "preview", "--minimal")
```

### Open in Day or Night theme
```powershell
Start-Process LgnReader.exe -ArgumentList @("C:\path\to\report.md", "--theme", "day")
Start-Process LgnReader.exe -ArgumentList @("C:\path\to\report.md", "--theme", "night")
```
