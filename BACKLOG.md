# Backlog

Future ideas approved by Andrei.

## Completed in v0.2.1

- [x] **`.txt` file association:** Setup associates `.txt` files by default (`associatetxt`, checked), and `install.ps1` does the same for the ZIP (`-SkipTxtFileAssoc`, `-AssociateTxt`). LgnReader appears in **Open with** even when Windows `UserChoice` keeps another default app. Uninstall restores the previous association. `.txt` files open as plain text and preview as escaped literal text.
- [x] **Editor line numbers alignment:** Line numbers are mapped from viewport coordinates into the gutter, accounting for the vertical inset and frame. The gutter repaints correctly after scrolling and layout changes; pixel-based regression tests cover insets, document margins, font sizes, wrapped lines, scrolling, width limiting, current-line highlighting, and Minimal/Zen mode.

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
- [x] **Setting to turn off the Welcome document (`general/showWelcome`):** Added `general/showWelcome` (default `true`) in `settings.ini`, checkbox **Show Welcome document on startup** in Preferences → Editor → Behavior, hot-reload & `--check-config` validation, and a tip in the Welcome document itself explaining how to disable it via Preferences (`Ctrl+,`) or an AI agent.
- [x] **Paste from system clipboard in Vim mode:** Added `Shortcuts/paste` (default `Ctrl+Shift+V`, plus `Shift+Insert`) working in Normal (after cursor), Insert (at cursor), and Visual (replace selection) modes while keeping `Ctrl+Shift+C` as Copy for AI; verified `"+y` / `"+p` system clipboard registers in FakeVim; documented in F1 cheat sheet, `AGENTS.md`, and `--check-config`.
- [x] **`Ctrl+S` saves in Vim mode:** Added a Vim bypass shortcut filter (`VimBypassFilter`) for `Ctrl+S` and paste shortcuts so Save works in Normal, Insert, and Visual modes while preserving Vim's own `Ctrl+V`/`Ctrl+R`/`Ctrl+O` and `:w`, covered by unit tests.
- [x] **Audit AI-agent settings documentation:** Audited `AGENTS.md`, `CLAUDE.md`, `skills/show-markdown/SKILL.md`, and `README.md` against `src/Preferences.cpp` and `src/CliOptions.cpp`: fixed the Windows config path (`%LOCALAPPDATA%\LegionFactory\LgnReader\`), removed the nonexistent `Shortcuts/preferences` key, added a single complete `settings.ini` reference table and exact built-in theme lists.
- [x] **Two distributions (per-user Inno Setup installer + portable ZIP):** Added `installer/lgnreader.iss` (per-user `%LOCALAPPDATA%\Programs\LgnReader`, Start Menu shortcut for Flow Launcher, user `PATH`, optional `.md` association, Apps & features uninstaller preserving user settings), kept portable ZIP + `install.ps1`/`uninstall.ps1`, and updated `.github/workflows/windows-build.yml` to build and upload both artifacts.

## Future Ideas (v0.3.0 candidates)

*(No open items yet.)*
