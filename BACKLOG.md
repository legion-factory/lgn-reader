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
  - The Welcome text itself must say how to turn it off: a line like «Чтобы больше не показывать этот текст, снимите галочку в Настройки (`Ctrl+,`) → …, или попросите ИИ-агента выставить `general/showWelcome=false`» (added by Andrey 01.01.2027).
  - Acceptance: switching the setting off (by UI or by editing `settings.ini`) stops the Welcome text on the next new document without restart; opening a `.md` file is unaffected.
- [ ] **Paste from the system clipboard in Vim mode (requested by Andrey 29.12.2026):**
  - Problem: in Vim mode `Ctrl+V` is visual block and `Ctrl+C` is Esc, so there is no convenient way to paste text copied in another app.
  - `Ctrl+Shift+V` is free: bind it to "Paste from system clipboard" in every mode (in Normal mode paste after the cursor, in Insert mode at the cursor, in Visual mode replace the selection). Make it a customizable `Shortcuts/paste` key.
  - Decision (Andrey, 29.12.2026): no separate plain-copy shortcut; `Ctrl+Shift+C` stays Copy for AI, copying works as it does today. `Shift+Insert` may be added as a second paste binding.
  - Make Vim registers `"+` / `"*` (`"+y`, `"+p`) work with the system clipboard in FakeVim, and consider an option `clipboard=unnamed` so plain `y`/`p` use it.
  - Agents can change the bindings through `settings.ini`; document them in `AGENTS.md`, the F1 cheat sheet and `--check-config` (conflict detection).
  - Acceptance: text copied in a browser pastes with `Ctrl+Shift+V` in Normal, Insert and Visual modes; existing shortcuts are unaffected.
- [ ] **`Ctrl+S` saves in Vim mode (requested by Andrey 01.01.2027):**
  - Today FakeVim runs with `nopasscontrolkey` (`src/Editor.cpp:574`), so it intercepts all Ctrl combos and `Ctrl+S` likely never reaches the Save action. In Vim itself `Ctrl+S` has no useful meaning.
  - Add a small whitelist of app shortcuts that bypass FakeVim in every mode: `Ctrl+S` (Save) and the future `Ctrl+Shift+V` (paste); keep Vim's own Ctrl commands (`Ctrl+V`, `Ctrl+R`, `Ctrl+O`, …) working.
  - Acceptance: `Ctrl+S` saves in Normal, Insert and Visual modes; `:w` still works; a test covers the whitelist.
- [ ] **Verify AI-agent instructions for changing settings are current (requested by Andrey 01.01.2027):**
  - Walk through `AGENTS.md`, `CLAUDE.md` and `skills/` against the real code (`src/Preferences.cpp`): every documented `settings.ini` key, section, default and config path must exist and behave as described; every user-relevant key in code must be documented; hot-reload and `--check-config` claims must be true.
  - Acceptance: a fresh agent, following only the docs, changes theme, a shortcut and the new Welcome setting on Andrey's laptop without guessing; the doc lists the keys in one table.
- [ ] **Two distributions: normal installer and portable ZIP (requested by Andrey 01.01.2027):**
  - Keep the portable ZIP (+ `install.ps1` / `uninstall.ps1` for agents and zero-admin use) and add a regular per-user setup `.exe` for people: install to `%LOCALAPPDATA%\Programs\LgnReader`, Start Menu shortcut (Flow Launcher finds it by "lgn"), optional `.md` association, user PATH, entry in "Apps & features" with a proper uninstaller, no admin rights. A starting point exists: `installer/windown3000.iss` (Inno Setup, inherited from upstream) — rename to LgnReader and adapt.
  - Settings location must be the same for both variants (portable mode only when `portable.flag` / `config\` is next to the exe); installing over an existing ZIP install keeps settings.
  - The release workflow builds both artifacts for each tag; README and `AGENTS.md` explain which to pick (people: setup, agents/portable: ZIP).
  - Acceptance: clean install, upgrade over 0.2.0, and uninstall all work on Andrey's laptop; uninstall removes only files it installed and leaves user settings unless asked.
