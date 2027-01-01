# AGENTS.md — AI Agent Guide for LgnReader

LgnReader is an AI-native, lightweight Markdown reader and editor for Windows built by [Legion Factory](https://legion-factory.dev).
This guide is the single source of truth for AI agents (Codex, Cursor, Claude Code, etc.) installing, launching, and customizing LgnReader without admin privileges or Windows Registry hacks for app settings.

---

## 1. Distributions — Which One to Pick

Every GitHub Release at `https://github.com/legion-factory/lgn-reader/releases` ships two x64 Windows builds:

| Artifact | Best for | Notes |
|---|---|---|
| `LgnReader-<ver>-Windows-x64-Setup.exe` | **Humans** | Per-user Inno Setup installer (no admin). Installs to `%LOCALAPPDATA%\Programs\LgnReader`, creates a Start Menu shortcut indexed by Flow Launcher (`lgn`), adds user `PATH` & optional default `.md` / `.txt` associations, registers in **Apps & features** with a clean uninstaller that keeps user settings. |
| `LgnReader-<ver>-Windows-x64.zip` | **AI agents & portable use** | Self-contained ZIP with `install.ps1` / `uninstall.ps1` for scripted zero-admin setup, or drop `portable.flag` next to `LgnReader.exe` to keep `config\` beside the executable. |

Both distributions share the exact same default settings location (`%LOCALAPPDATA%\LegionFactory\LgnReader\settings.ini`), so upgrading from ZIP to Setup (or vice versa) preserves all user settings and custom themes.

### Zero-Admin Agent Install (Portable ZIP)

1. Download `LgnReader-<version>-Windows-x64.zip` from GitHub Releases.
2. Verify SHA-256:
   ```powershell
   Get-FileHash LgnReader-0.2.1-Windows-x64.zip -Algorithm SHA256
   ```
3. Extract into `%LOCALAPPDATA%\Programs\LgnReader`:
   ```powershell
   Expand-Archive -Path LgnReader-0.2.1-Windows-x64.zip -DestinationPath "$env:LOCALAPPDATA\Programs\LgnReader" -Force
   ```
4. Run `install.ps1` (no admin rights required):
   ```powershell
   powershell -ExecutionPolicy Bypass -File "$env:LOCALAPPDATA\Programs\LgnReader\install.ps1"
   ```
   - Creates `LgnReader.lnk` in user Start Menu (indexed by **Flow Launcher** and Windows Search).
   - Adds the folder to user `PATH` and registers `HKCU\...\App Paths\LgnReader.exe`.
   - Associates `.md`, `.markdown`, and `.txt` in `HKCU` by default (pass `-SkipFileAssoc` to skip all, `-SkipTxtFileAssoc` to skip only `.txt`, or `-SkipFileAssoc -AssociateTxt` to associate only `.txt`).
5. To uninstall cleanly, run `uninstall.ps1`.

---

### File Associations and Silent Installation

The installer tasks `associatemd` and `associatetxt` are checked by default. To install silently with all default integration tasks:

```powershell
LgnReader-0.2.1-Windows-x64-Setup.exe /SILENT /TASKS="addtopath,associatemd,associatetxt"
```

Use `/MERGETASKS="associatetxt"` to add the `.txt` task to the installer's default selection.

`.txt` registration (`txt-association.ps1`, shared by both distributions) creates `LgnReader.Text` and registers LgnReader under `.txt\OpenWithProgids` and `Applications\LgnReader.exe`, so it appears in **Open with**. Windows `UserChoice` takes precedence if the user previously selected another default app; change it through **Open with** or Windows **Settings → Default apps**. Both uninstallers restore the previous `.txt` association only if LgnReader is still registered, and remove only LgnReader's entries.

`.txt` files are edited as plain text. Their preview and HTML export show escaped literal text with whitespace preserved.

## 2. Launching LgnReader from the CLI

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

# Validate settings.ini, themes, general/showWelcome, and shortcuts (exits 0 if OK, 1 on error)
LgnReader.exe --check-config

# Print version
LgnReader.exe --version
```

**Notes:**
- `--mode` overrides pane visibility for that launch without overwriting saved `window/editorVisible` / `window/previewVisible`.
- `--minimal` hides the menu bar, toolbar, and status bar for that launch without changing `window/minimalUi`. When Vim mode is enabled, the status bar remains visible so the Vim command line stays reachable. Toggle Minimal UI at any time with `Ctrl+Shift+M` (`Shortcuts/toggleMinimalUi`).
- Open Preferences anytime (including in Minimal UI) with `Ctrl+,`.

---

## 3. Customizing Configuration (`settings.ini`)

LgnReader stores all settings in a plain-text INI file — **not** the Windows Registry — and **hot-reloads** edits within ~350 ms without restarting (watching the config directory, `settings.ini`, `themes/editor/`, and `themes/preview/`).

### Config Directory Resolution Order
1. Environment variable `LGNREADER_CONFIG_DIR` (if set)
2. Portable mode: `<exe_dir>\config\` (if `portable.flag`, `config\settings.ini`, or a `config\` folder exists next to `LgnReader.exe`)
3. Default OS location (`QStandardPaths::AppConfigLocation`):
   - **Windows:** `%LOCALAPPDATA%\LegionFactory\LgnReader\` (e.g. `C:\Users\<user>\AppData\Local\LegionFactory\LgnReader\settings.ini`)
   - **Linux:** `~/.config/LegionFactory/LgnReader/settings.ini`
   - **macOS:** `~/Library/Preferences/LegionFactory/LgnReader/settings.ini`

(Humans can also open this folder via **Help → Open Config Folder**, and agents can confirm the active path by running `LgnReader.exe --check-config`.)

### Complete `settings.ini` Reference

In Qt INI format, a key `section/key` lives under `[section]` as `key=value`. Every user-relevant key implemented in `src/Preferences.cpp` is listed below:

| Key (`section/key`) | Type | Default | Description |
|---|---|---|---|
| `general/showWelcome` | bool | `true` | Show the Welcome document when opening a new empty window. Set `false` to open a blank document. |
| `editor/styleName` | string | `Tomorrow+` | Editor syntax theme name (built-in or `themes/editor/<Name>.style`). |
| `editor/fontFamily` | string | `Consolas` (Win) / `Menlo` (macOS) / `Monospace` (Linux) | Monospace font family in the editor. |
| `editor/fontSize` | int | `14` | Editor font size in points. |
| `editor/horizontalInset` | int | `15` | Horizontal editor padding in px. |
| `editor/verticalInset` | int | `30` | Vertical editor padding in px. |
| `editor/lineSpacing` | real | `3.0` | Extra line spacing in px. |
| `editor/widthLimited` | bool | `false` | Limit and center the editor text column to `editor/maximumWidth`. |
| `editor/maximumWidth` | int | `800` | Max editor text column width in px when `editor/widthLimited=true`. |
| `editor/onRight` | bool | `false` | Place the editor pane on the right side of the preview pane. |
| `editor/showWordCount` | bool | `true` | Show word/character count in the status bar. |
| `editor/syncScrolling` | bool | `true` | Synchronize scrolling between editor and preview. |
| `editor/completeMatching` | bool | `true` | Auto-complete matching brackets and quotes. |
| `editor/autoIncrementLists` | bool | `true` | Auto-increment numbered lists on Enter. |
| `editor/convertTabs` | bool | `true` | Convert Tab key to spaces. |
| `editor/ensureNewline` | bool | `true` | Ensure a trailing newline when saving. |
| `editor/autoReload` | bool | `true` | Silently reload open files when modified externally on disk (350 ms debounce). |
| `editor/vimMode` | bool | `false` | Enable FakeVim modal editing. |
| `editor/showLineNumbers` | bool | `true` | Show line numbers in the editor gutter. |
| `markdown/tables` | bool | `true` | Enable GitHub-flavored Markdown tables. |
| `markdown/fencedCode` | bool | `true` | Enable fenced code blocks (``` ``` ```). |
| `markdown/autolink` | bool | `true` | Automatically turn URLs into links. |
| `markdown/strikethrough` | bool | `true` | Enable `~~strikethrough~~`. |
| `markdown/underline` | bool | `false` | Enable `_underline_` extension. |
| `markdown/superscript` | bool | `false` | Enable `^superscript`. |
| `markdown/highlight` | bool | `false` | Enable `==highlight==`. |
| `markdown/footnotes` | bool | `false` | Enable Markdown footnotes. |
| `markdown/math` | bool | `true` | Enable LaTeX math parsing. |
| `markdown/smartyPants` | bool | `false` | Enable typographic quotes/dashes (SmartyPants). |
| `html/styleName` | string | `GitHub2` | Preview CSS theme name (built-in or `themes/preview/<Name>.css`). |
| `html/taskList` | bool | `true` | Render `- [ ]` / `- [x]` checkboxes in preview. |
| `html/hardWrap` | bool | `false` | Treat single line breaks as `<br>`. |
| `html/mathJax` | bool | `true` | Render math expressions via MathJax. |
| `html/mathJaxInline` | bool | `false` | Allow single-dollar `$...$` inline math. |
| `html/syntaxHighlight` | bool | `true` | Syntax-highlight fenced code blocks in preview. |
| `html/highlightTheme` | string | `default` | Code syntax highlighting theme name in preview. |
| `html/lineNumbers` | bool | `false` | Show line numbers on code blocks in preview. |
| `html/mermaid` | bool | `false` | Render Mermaid diagrams in preview. |
| `html/graphviz` | bool | `false` | Render Graphviz diagrams in preview. |
| `html/frontMatter` | bool | `false` | Detect and strip YAML front matter in preview. |
| `html/renderTOC` | bool | `false` | Render table of contents. |
| `window/editorVisible` | bool | `true` | Default visibility of the editor pane. |
| `window/previewVisible` | bool | `true` | Default visibility of the preview pane. |
| `window/minimalUi` | bool | `false` | Start in Minimal UI (hidden menu/toolbar/status bar). |
| `Themes/dayEditorTheme` | string | `Solarized (Light)+` | Editor theme applied by Day mode (`--theme day` / Day-Night toggle). |
| `Themes/dayPreviewTheme` | string | `Solarized (Light)` | Preview CSS applied by Day mode. |
| `Themes/nightEditorTheme` | string | `Solarized (Dark)+` | Editor theme applied by Night mode (`--theme night` / Day-Night toggle). |
| `Themes/nightPreviewTheme` | string | `Solarized (Dark)` | Preview CSS applied by Night mode. |
| `Shortcuts/toggleEditor` | string | `Ctrl+Shift+E` | Toggle Editor pane. |
| `Shortcuts/togglePreview` | string | `Ctrl+Shift+P` | Toggle Preview pane. |
| `Shortcuts/copyForAi` | string | `Ctrl+Shift+C` | Copy selected context for AI. |
| `Shortcuts/paste` | string | `Ctrl+Shift+V` | Paste from system clipboard in every mode including Vim Normal/Insert/Visual (`Shift+Insert` is always an additional binding). |
| `Shortcuts/showShortcuts` | string | `F1` | Open Keyboard Shortcuts cheat sheet. |
| `Shortcuts/toggleMinimalUi` | string | `Ctrl+Shift+M` | Toggle Minimal UI. |
| `Shortcuts/toggleDayNight` | string | `Ctrl+Shift+T` | Toggle Day / Night theme pair. |
| `Shortcuts/formatTable` | string | `Ctrl+Shift+A` | Format Markdown table at cursor. |

*(Internal Qt binary keys `window/geometry`, `window/state`, and `window/splitter` are managed automatically by LgnReader; do not edit them by hand. Built-in window shortcuts `Ctrl+S` for Save and `Ctrl+,` for Preferences are fixed and always work, including in Vim mode and Minimal UI.)*

### Built-In Theme Names

- **Editor themes (`editor/styleName`, `Themes/*EditorTheme`):**
  `Mou Fresh Air`, `Mou Fresh Air+`, `Mou Night`, `Mou Night+`, `Mou Paper`, `Mou Paper+`, `Solarized (Dark)`, `Solarized (Dark)+`, `Solarized (Light)`, `Solarized (Light)+`, `Tomorrow`, `Tomorrow+`, `Tomorrow Blue`, `Writer`, `Writer+`
- **Preview CSS themes (`html/styleName`, `Themes/*PreviewTheme`):**
  `GitHub`, `GitHub2`, `GitHub-2020`, `GitHub Tomorrow`, `Clearness`, `Clearness Dark`, `Solarized (Light)`, `Solarized (Dark)`

### Always Validate After Editing

```powershell
LgnReader.exe --check-config
```

`--check-config` verifies:
- `settings.ini` parses cleanly
- `general/showWelcome` is a valid boolean (`true`/`false`/`1`/`0`)
- `editor/styleName` and `html/styleName` resolve to valid built-in or custom themes
- Day/Night theme pairs exist (warnings if missing)
- All `Shortcuts/*` keys are valid Qt key sequences and warns on duplicate bindings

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
