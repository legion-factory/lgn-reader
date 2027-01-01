# LgnReader

A fast, lightweight, AI-native Markdown viewer and editor for Windows (with Qt 6 cross-platform core), forked from WinDown 3000 / MacDown 3000 by Legion Factory.

## Git Commit Rules

- **Never** add `Co-authored-by`, `Signed-off-by`, or any trailer that references Claude, AI, Copilot, or any tool.
- **Never** mention Claude Code, AI assistance, or automation in commit messages.
- Commit messages should read as if written by a human developer. Keep them concise and technical.
- Use the project's existing git author config — do not override `user.name` or `user.email`.
- Do not use `--no-verify` or skip hooks.

## Development Paradigm

**Test first, release next.** Every aspect of this application must be tested before any release.

### Testing Requirements
- **Unit tests** cover core logic: `MarkdownRenderer`, `ThemeParser`, `Preferences` (INI persistence, hot-reload, validation), `CliOptions` (`--check-config`), `Document`, `Editor` (bracket pairing, list continuation, word count, FakeVim bypass whitelist & clipboard paste), `MarkdownTableFormatter`.
- **UI/E2E tests** exercise `Editor` and `MainWindow` helpers via Qt Test (`QTest`) under `QT_QPA_PLATFORM=offscreen`.
- **All tests run on every commit** via CI — builds that fail tests must not be released.
- **New features require tests** before they can be merged.

### Test Framework
- Google Test (`gtest`) + Qt Test (`QTest`)
- Tests live in `tests/`
- CI runs `ctest --output-on-failure` after build

## Architecture

- **Language**: C++17 with Qt 6
- **Build system**: CMake 3.21+
- **Markdown parser**: Hoedown 3.0.7 (C library, fetched via CMake FetchContent)
- **Preview**: WebView2 on Windows, QWebEngineView fallback
- **Preferences**: Plain-text `settings.ini` (`QSettings::IniFormat`) with 350 ms hot-reload watcher — see `AGENTS.md` for the full key table and config directory resolution (`%LOCALAPPDATA%\LegionFactory\LgnReader\settings.ini` on Windows, or `<exe_dir>\config\` in portable mode).
- **Vim Mode**: Bundled FakeVim (`third_party/fakevim/`) with an app-shortcut bypass filter for `Ctrl+S` and system-clipboard paste (`Ctrl+Shift+V` / `Shift+Insert`).
- **Syntax highlighting**: `QSyntaxHighlighter` with MacDown `.style` theme format

### Key source files
- `src/MainWindow.cpp` — Main window, menus, toolbar, shortcuts, Welcome document, Minimal UI
- `src/Document.cpp` — Document model, file I/O, external auto-reload, render coordination
- `src/Editor.cpp` — Markdown editor, FakeVim integration, bypass whitelist, system clipboard paste
- `src/CliOptions.cpp` — CLI argument parsing (`--mode`, `--line`, `--theme`, `--minimal`, `--check-config`)
- `src/MarkdownRenderer.cpp` — Hoedown wrapper, HTML template generation
- `src/MarkdownHighlighter.cpp` — Editor syntax highlighting
- `src/PreviewWidget.cpp` — WebView2 / QWebEngine preview
- `src/Preferences.cpp` — INI-backed settings and theme discovery
- `src/PreferencesDialog.cpp` — Tabbed preferences UI (Editor, Markdown, Preview, Shortcuts)
- `src/ShortcutsDialog.cpp` — F1 keyboard shortcuts cheat sheet
- `src/ThemeParser.cpp` — MacDown `.style` theme file parser

### Resources
- `resources/styles/` — 8 built-in preview CSS themes
- `resources/themes/` — 15 built-in editor themes
- `resources/extensions/` — Mermaid, Graphviz, tasklist JS

## Build

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DWINDOWN_USE_WEBVIEW2=OFF
cmake --build build --config Release
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

## CI/CD

- GitHub Actions: `.github/workflows/windows-build.yml`
- Builds on every push to `main`, pull requests, and `v*` tags
- Produces two Windows x64 artifacts:
  - Portable ZIP (`LgnReader-<ver>-Windows-x64.zip`, with `install.ps1` / `uninstall.ps1`)
  - Per-user Inno Setup installer (`LgnReader-<ver>-Windows-x64-Setup.exe`, from `installer/lgnreader.iss`)
