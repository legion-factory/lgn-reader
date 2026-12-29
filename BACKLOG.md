# Backlog

Future ideas approved by Andrei.

## Completed in v0.2.0

- [x] **Windows taskbar icon fix:** Embedded multi-size `lgnreader.ico` (16/24/32/48/64/128/256 px) directly on the `LgnReader` executable target via `resources/windown3000.rc`, set `SetCurrentProcessExplicitAppUserModelID(L"LegionFactory.LgnReader")`, and added CI verification for `RT_GROUP_ICON` / `RT_ICON`.
- [x] **Window chrome theme inheritance:** Menu bar, dropdown menus, toolbar (with dynamically re-tinted icons), status bar, and splitter inherit colors from the active editor color scheme in both dark and light themes.
- [x] **Easter egg theme inheritance + Blueprint Robo-Octopus SVG:** Terminal easter egg inherits active theme colors and always shows the approved monochrome blueprint robo-octopus SVG perched on the bottom-right corner.
- [x] **Day / Night theme switcher:** Configurable Day & Night editor/preview pairs in Preferences & `settings.ini`, customizable shortcut (`Ctrl+Shift+T`), and CLI flag `--theme day|night`.
- [x] **Optional Vim-lite editor mode:** Normal / Insert / Visual / Visual-Line modes, core motions & edits, search hooks, block cursor, status-bar indicator, Preferences toggle, and `ctest` unit tests.
- [x] **Windows WebView2 build (`-DWINDOWN_USE_WEBVIEW2=ON`):** Lightweight Windows preview build replacing bundled QtWebEngine.
- [x] **Format / align Markdown tables:** Align Markdown tables (column widths, pipes, and alignment markers) via toolbar/menu button, configurable keyboard shortcut (`Ctrl+Shift+A`), and editor context-menu items **"Format table"** (table at cursor) and **"Format all tables"** (entire file).
- [x] **Editor line numbers gutter:** IDE-style line numbers along the left gutter in edit mode, themed for Day/Night contrast, enabled by default, with a Preferences toggle (`editor/showLineNumbers`).
- [x] **Centered editor text column (wire `Limit editor width`):** `editor/widthLimited` and `editor/maximumWidth` now center the text column with symmetric margins; the line-number gutter stays attached to the text column on resize.
- [x] **Preferences audit (dead / unwired settings):** Wired previously unused controls (`widthLimited`/`maximumWidth`, live `editorOnRight`, Graphviz, TOC, preview code line numbers, task-list HTML, SmartyPants, Day/Night shortcut editor) so Preferences matches runtime behavior.
- [x] **Investigate occasional typing lag (Vim and normal mode):** Preview updates are debounced to 180 ms and patch `#lgn-content` in place instead of navigating a full HTML document on every keystroke, removing the ~1 s UI-thread stalls.
- [x] **Smooth scrolling:** Editor wheel scrolling animates in pixel steps; preview uses the engine scroll animator and no longer jumps because of full-page reloads.
- [x] **Eliminate white flash on preview re-render:** Preview background matches the active CSS theme on WebView2 and QtWebEngine; live edits update the DOM in place instead of reloading a blank page.
- [x] **Preserve preview scroll position while editing:** Live preview updates keep the current scroll offset (and stay aligned with the editor when scroll sync is on) on both WebView2 and QtWebEngine.
- [x] **Show Vim command line in Minimal/Zen mode:** The Vim command/status bar (`:`, `/`, pending keystrokes, mode indicator) stays visible at the bottom in Minimal/Zen mode whenever Vim mode is active.

## Future Ideas (v0.3.0 candidates)

- [ ] **Setting to turn off the Welcome document (requested by Andrey 29.12.2026, it now gets in the way):**
  - Add a setting (e.g. `general/showWelcome`, default `true` for new users) in `settings.ini`; when `false`, a new or empty window opens a blank document instead of the "Welcome to LgnReader" text (`src/MainWindow.cpp`, welcome block around line 202).
  - Expose it in the Settings dialog as a checkbox «Показывать приветственный текст» / "Show Welcome document".
  - AI agents must be able to change it the same way as other settings: document the key in `AGENTS.md` and the settings skill, pick it up via config hot-reload, and validate it in `--check-config`.
  - Acceptance: switching the setting off (by UI or by editing `settings.ini`) stops the Welcome text on the next new document without restart; opening a `.md` file is unaffected.
- [ ] **Copy/paste with the system clipboard in Vim mode (requested by Andrey 29.12.2026):**
  - Problem: in Vim mode `Ctrl+V` is visual block and `Ctrl+C` is Esc, so there is no convenient way to paste text copied in another app.
  - `Ctrl+Shift+V` is free: bind it to "Paste from system clipboard" in every mode (in Normal mode paste after the cursor, in Insert mode at the cursor, in Visual mode replace the selection). Make it a customizable `Shortcuts/paste` key.
  - `Ctrl+Shift+C` is already taken by Copy for AI. Proposed copy binding: `Ctrl+Insert` (classic Windows, not used by Vim), plus `Shift+Insert` as a second paste binding; a customizable `Shortcuts/copy` key. Open question for Andrey: keep Copy for AI on `Ctrl+Shift+C`, or move it (e.g. `Ctrl+Alt+C`) and give `Ctrl+Shift+C` to plain copy.
  - Make Vim registers `"+` / `"*` (`"+y`, `"+p`) work with the system clipboard in FakeVim, and consider an option `clipboard=unnamed` so plain `y`/`p` use it.
  - Agents can change the bindings through `settings.ini`; document them in `AGENTS.md`, the F1 cheat sheet and `--check-config` (conflict detection).
  - Acceptance: text copied in a browser pastes with `Ctrl+Shift+V` in Normal, Insert and Visual modes; copied text from LgnReader pastes in another app; existing shortcuts are unaffected.

