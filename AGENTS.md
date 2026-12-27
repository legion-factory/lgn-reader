# AGENTS.md — AI Agent Guide for LgnReader

LgnReader is an AI-native, lightweight Markdown reader and editor for Windows built by [Legion Factory](https://legion-factory.dev).
This file explains how an AI coding/desktop agent (Codex, Cursor, Claude Code, etc.) can install, launch, and customize LgnReader for its human without requiring admin privileges or touching the Windows Registry for app settings.

---

## 1. Zero-Admin Windows Installation

1. Download `LgnReader-<version>-Windows-x64.zip` from GitHub Releases at `https://github.com/legion-factory/lgn-reader/releases`.
2. Verify the SHA-256 checksum:
   ```powershell
   Get-FileHash LgnReader-0.2.0-Windows-x64.zip -Algorithm SHA256
   ```
3. Extract into a user-writable directory, e.g. `%LOCALAPPDATA%\Programs\LgnReader`:
   ```powershell
   Expand-Archive -Path LgnReader-0.2.0-Windows-x64.zip -DestinationPath "$env:LOCALAPPDATA\Programs\LgnReader" -Force
   ```
4. Run `install.ps1` inside the extracted folder (no admin rights required):
   ```powershell
   powershell -ExecutionPolicy Bypass -File "$env:LOCALAPPDATA\Programs\LgnReader\install.ps1"
   ```
   - Creates `LgnReader.lnk` in Start Menu (automatically indexed by **Flow Launcher** and Windows Search).
   - Adds the folder to user `PATH` and registers `HKCU\...\App Paths\LgnReader.exe`.
   - Associates `.md` and `.markdown` in `HKCU` (pass `-SkipFileAssoc` to skip file associations).
5. To uninstall cleanly, run `uninstall.ps1`.

---

## 2. Launching LgnReader from the CLI

LgnReader supports agent-friendly CLI flags:

```powershell
# Open a Markdown file directly in preview-only mode
LgnReader.exe "C:\Users\alice\docs\report.md" --mode preview
LgnReader.exe "C:\Users\alice\docs\report.md" --mode preview --minimal

# Launch with configured Day or Night theme pair
LgnReader.exe "C:\Users\alice\docs\report.md" --theme day
LgnReader.exe "C:\Users\alice\docs\report.md" --theme night

# Open in split or editor-only mode and jump straight to line 42
LgnReader.exe "C:\Users\alice\docs\spec.md:42" --mode split
LgnReader.exe "C:\Users\alice\docs\spec.md" --line 42 --mode editor

# Validate settings.ini, themes, and shortcuts (exits 0 if OK, 1 on error)
LgnReader.exe --check-config
```

**Note:** Passing `--mode` overrides the layout for that launch without overwriting the user's saved pane visibility defaults.

---

## 3. Customizing Configuration (`settings.ini`)

LgnReader stores all settings in a plain-text INI file — **not** the Windows Registry — and **hot-reloads** changes within ~350 ms without restarting.

### Config Directory Resolution Order
1. Environment variable `LGNREADER_CONFIG_DIR` (if set)
2. Portable mode: `<exe_dir>\config\` (if `portable.flag` or `config\` exists next to `LgnReader.exe`)
3. Default Windows location: `%APPDATA%\LegionFactory\LgnReader\`

(Humans can also open it via **Help → Open Config Folder**.)

### Key `settings.ini` Options

```ini
[editor]
styleName=Solarized (Dark)
fontFamily=Consolas
fontSize=14
horizontalInset=15
verticalInset=30
lineSpacing=3.0
widthLimited=false
maximumWidth=800
showLineNumbers=true
syncScrolling=true
autoReload=true
vimMode=false

[html]
styleName=Solarized (Dark)
syntaxHighlight=true
taskList=true
mermaid=false

[window]
editorVisible=true
previewVisible=true

[Themes]
dayEditorTheme=Solarized (Light)+
dayPreviewTheme=Solarized (Light)
nightEditorTheme=Solarized (Dark)+
nightPreviewTheme=Solarized (Dark)

[Shortcuts]
toggleEditor=Ctrl+Shift+E
togglePreview=Ctrl+Shift+P
toggleMinimalUi=Ctrl+Shift+M
toggleDayNight=Ctrl+Shift+T
copyForAi=Ctrl+Shift+C
preferences=Ctrl+,
showShortcuts=F1
formatTable=Ctrl+Shift+A
```

After editing `settings.ini`, always verify with:
```powershell
LgnReader.exe --check-config
```

---

## 4. Creating Custom Themes (`themes/`)

Drop custom theme files into the config directory's `themes/` folders. LgnReader discovers them automatically and hot-reloads edits immediately:

- **Editor themes:** `<config_dir>\themes\editor\<ThemeName>.style`
- **Preview CSS themes:** `<config_dir>\themes\preview\<ThemeName>.css`

### Minimal Custom Editor Theme Example (`themes/editor/MidnightTeal.style`)

```text
editor
foreground: eee8d5
background: 002b36
caret: 2aa198

editor-selection
foreground: 002b36
background: 2aa198

H1
foreground: 268bd2
font-style: bold

CODE
foreground: 2aa198
```

### Minimal Custom Preview Theme Example (`themes/preview/MidnightTeal.css`)

```css
body {
  background-color: #002b36;
  color: #eee8d5;
  font-family: "Segoe UI", system-ui, sans-serif;
  line-height: 1.6;
  max-width: 860px;
  margin: 0 auto;
  padding: 24px;
}
a { color: #2aa198; }
code, pre { background-color: #073642; color: #93a1a1; border-radius: 4px; }
```

Then set `editor/styleName=MidnightTeal` and `html/styleName=MidnightTeal` in `settings.ini` and run `LgnReader.exe --check-config`.

---

## 5. Ready-to-Use Agent Skill Template

A ready-to-install skill template for showing Markdown reports and specs to your human is included at:

`skills/show-markdown/SKILL.md`

## Minimal UI

`--minimal` hides the menu bar, toolbar, and status bar for that launch without changing the saved `window/minimalUi` preference. Toggle it later with `Ctrl+Shift+M` (customizable as `Shortcuts/toggleMinimalUi`). A small hint at the bottom restores the menus.


Open Preferences with the classic shortcut `Ctrl+,` (View → Preferences). It works in Minimal UI because the action is a window shortcut.
