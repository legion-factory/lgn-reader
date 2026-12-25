# LgnReader

**LgnReader** is a fast, lightweight, **AI-native** Markdown reader and editor for Windows by [Legion Factory](https://legion-factory.dev).

Built as a focused fork of [WinDown 3000](https://github.com/andrewhofmann/WinDown3000) (incorporating the `Document::startNew()` fix from [danielwjohnston/WinDown3000](https://github.com/danielwjohnston/WinDown3000)), LgnReader fixes the needless save prompt on launch while keeping full **Solarized Dark** support and adding first-class ergonomics for humans working alongside AI agents.

## Key Features (v0.1.0)

- **Instant double-click `.md` opening:** No bogus "Save changes to Welcome document?" prompt, plus fixed `File → New` path handling.
- **Built-in Solarized Dark + custom `themes/`:** Ships with Solarized Dark (editor & preview) and automatically discovers custom `.style` and `.css` themes in your config folder with live hot-reload.
- **Text-based `settings.ini` (no Registry hacks):** Easy to read, version, or let your AI agent customize. Changes hot-reload automatically.
- **Silent Auto-Reload:** Watches the open `.md` file with a 350 ms debounce and silently refreshes when an AI agent or external tool updates it on disk (while keeping unsaved human edits safe).
- **Copy Context for AI (`Ctrl+Shift+C`):** Copies the file path, line numbers, and fenced Markdown selection from either the editor or preview pane ready to paste into any AI chat.
- **Vim-safe customizable shortcuts + Cheat Sheet (`F1`):** Defaults avoid Vim conflicts (`Ctrl+Shift+E` Toggle Editor, `Ctrl+Shift+P` Toggle Preview, `Ctrl+Shift+C` Copy for AI, `F1` Shortcuts sheet, `Ctrl+,` Preferences). Rebindable in **Preferences → Shortcuts**.
- **Remembered pane layout + Cyberpunk Easter Egg:** Remembers your editor/preview visibility across launches, and shows a terminal easter egg with live shortcut hints and restore buttons if both panes are hidden.
- **Minimal UI (`Ctrl+Shift+M` or `--minimal`) hides menus, toolbar, and status bar.
- **Agent-friendly CLI:**** Supports `file.md:42`, `--line N`, `--mode preview|editor|split`, and `--check-config`.
- **Zero-admin Windows setup:** Includes `install.ps1` / `uninstall.ps1` for Start Menu (Flow Launcher ready), user `PATH`, and `.md` association.
- **AI Agent docs & Skill:** Includes [`AGENTS.md`](AGENTS.md) and [`skills/show-markdown/SKILL.md`](skills/show-markdown/SKILL.md).

## Quick Start (Windows 10/11 x64)

1. Download the portable ZIP (`LgnReader-0.1.0-Windows-x64.zip`) and extract it (e.g. to `%LOCALAPPDATA%\Programs\LgnReader`).
2. Run `LgnReader.exe` directly, or run `install.ps1` for Start Menu / Flow Launcher / `PATH` / `.md` integration.
3. Want your AI agent to install or theme it for you? Point your agent to [`AGENTS.md`](AGENTS.md).

## Credits & License

LgnReader is licensed under the **MIT License** (see [`LICENSE/lgnreader.txt`](LICENSE/lgnreader.txt)).

LgnReader is a fork of **WinDown 3000** by Andrew Hofmann (with the `Document::startNew()` fix by `danielwjohnston`), which is based on **MacDown 3000** by Schuyler Erle and **MacDown** by Tzu-ping Chung. All upstream and bundled third-party licenses are preserved intact in the [`LICENSE/`](LICENSE/) directory.

---

Made by [Legion Factory](https://legion-factory.dev).
