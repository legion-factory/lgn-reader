# LgnReader

**LgnReader** is a fast, lightweight, **AI-native** Markdown reader and editor for Windows by [Legion Factory](https://legion-factory.dev).

Built as a focused fork of [WinDown 3000](https://github.com/andrewhofmann/WinDown3000) (incorporating the `Document::startNew()` fix from [danielwjohnston/WinDown3000](https://github.com/danielwjohnston/WinDown3000)), LgnReader fixes the needless save prompt on launch while keeping full **Solarized Dark / Light** support and adding first-class ergonomics for humans working alongside AI agents.

## Key Features (v0.2.0)

- **Lightweight Windows WebView2 Preview:** Uses Windows' built-in Edge WebView2 runtime instead of bundling Chromium, keeping the portable ZIP compact (~15–20 MB).
- **Cohesive Themed Chrome:** Menu bar, dropdown menus, formatting toolbar (with auto-tinted icons), status bar, and splitter all dynamically inherit the active editor color scheme in both dark and light themes.
- **Day / Night Theme Switcher (`Ctrl+Shift+T`, top toolbar button, & `--theme day|night`):** Configure separate Day and Night editor+preview theme pairs in Preferences or `settings.ini` and flip between them from the top toolbar, hotkey, or CLI flag.
- **Full Vim Mode (FakeVim):** Toggleable right from the top toolbar (**VIM** button), **View → Vim Mode**, or **Preferences → Editor** (`editor/vimMode=true`). Powered by Qt Creator's [FakeVim](https://github.com/hluk/FakeVim) engine (`cw`, `ciw`, `di"`, `ca(`, `f`/`t`, counts like `3j`/`2dw`, `.` repeat, `u`/`Ctrl+R`, visual & visual-block, `/`/`n`/`N`, registers, macros, `:w`, `:q`, `:wq`, `:s///g`, etc.) with themed status/command bar.
- **Themed Terminal Easter Egg + Blueprint Robo-Octopus:** Hiding both panes reveals a WezTerm-style terminal that inherits the active color scheme and greets you with the Legion Factory blueprint robo-octopus SVG perched on the bottom-right corner.
- **Instant double-click `.md` opening:** No bogus "Save changes to Welcome document?" prompt, plus fixed `File → New` path handling.
- **Built-in Solarized Dark & Light + custom `themes/`:** Automatically discovers custom `.style` and `.css` themes in your config folder with live hot-reload.
- **Text-based `settings.ini` (no Registry hacks):** Easy to read, version, or let your AI agent customize. Changes hot-reload automatically.
- **Silent Auto-Reload:** Watches the open `.md` file with a 350 ms debounce and silently refreshes when an AI agent or external tool updates it on disk (while keeping unsaved human edits safe).
- **Copy Context for AI (`Ctrl+Shift+C`):** Copies the file path, line numbers, and fenced Markdown selection from either the editor or preview pane ready to paste into any AI chat.
- **Vim-safe customizable shortcuts + Cheat Sheet (`F1`):** `Ctrl+Shift+E` Toggle Editor, `Ctrl+Shift+P` Toggle Preview, `Ctrl+Shift+C` Copy for AI, `Ctrl+Shift+M` Minimal UI, `Ctrl+Shift+T` Day/Night theme, `F1` Shortcuts sheet, `Ctrl+,` Preferences.
- **Minimal UI (`Ctrl+Shift+M` or `--minimal`):** Hides menus, toolbar, and status bar. When Vim mode is on, the Vim command/status line stays visible.
- **Editor polish:** Line-number gutter, optional centered max-width column, Markdown table alignment (`Ctrl+Shift+A`), and live preview updates that keep theme colors and scroll position.
- **Agent-friendly CLI:** Supports `file.md:42`, `--line N`, `--mode preview|editor|split`, `--theme day|night`, `--minimal`, and `--check-config`.
- **Zero-admin Windows setup:** Includes `install.ps1` / `uninstall.ps1` for Start Menu (Flow Launcher ready), user `PATH`, and `.md` association.
- **AI Agent docs & Skill:** Includes [`AGENTS.md`](AGENTS.md) and [`skills/show-markdown/SKILL.md`](skills/show-markdown/SKILL.md).

## Quick Start (Windows 10/11 x64)

1. Download the portable ZIP (`LgnReader-0.2.0-Windows-x64.zip`) and extract it (e.g. to `%LOCALAPPDATA%\Programs\LgnReader`).
2. Run `LgnReader.exe` directly, or run `install.ps1` for Start Menu / Flow Launcher / `PATH` / `.md` integration.
3. Want your AI agent to install or theme it for you? Point your agent to [`AGENTS.md`](AGENTS.md).

## Credits & License

LgnReader is licensed under the **GNU General Public License v3.0 (GPL-3.0)** (see [`LICENSE/lgnreader.txt`](LICENSE/lgnreader.txt) and [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md)).

LgnReader is a fork of **WinDown 3000** by Andrew Hofmann (with the `Document::startNew()` fix by `danielwjohnston`), which is based on **MacDown 3000** by Schuyler Erle and **MacDown** by Tzu-ping Chung. All upstream and bundled third-party licenses are preserved intact in the [`LICENSE/`](LICENSE/) directory.

---

Made by [Legion Factory](https://legion-factory.dev).
