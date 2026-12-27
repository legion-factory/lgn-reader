# Backlog

Future ideas approved by Andrei.

## Completed in v0.2.0

- [x] **Windows taskbar icon fix:** Embedded multi-size `lgnreader.ico` (16/24/32/48/64/128/256 px) directly on the `LgnReader` executable target via `resources/windown3000.rc`, set `SetCurrentProcessExplicitAppUserModelID(L"LegionFactory.LgnReader")`, and added CI verification for `RT_GROUP_ICON` / `RT_ICON`.
- [x] **Window chrome theme inheritance:** Menu bar, dropdown menus, toolbar (with dynamically re-tinted icons), status bar, and splitter inherit colors from the active editor color scheme in both dark and light themes.
- [x] **Easter egg theme inheritance + Blueprint Robo-Octopus SVG:** Terminal easter egg inherits active theme colors and always shows the approved monochrome blueprint robo-octopus SVG perched on the bottom-right corner.
- [x] **Day / Night theme switcher:** Configurable Day & Night editor/preview pairs in Preferences & `settings.ini`, customizable shortcut (`Ctrl+Shift+T`), and CLI flag `--theme day|night`.
- [x] **Optional Vim-lite editor mode:** Normal / Insert / Visual / Visual-Line modes, core motions & edits, search hooks, block cursor, status-bar indicator, Preferences toggle, and `ctest` unit tests.
- [x] **Windows WebView2 build (`-DWINDOWN_USE_WEBVIEW2=ON`):** Lightweight Windows preview build replacing bundled QtWebEngine.

## Future Ideas (v0.3.0 candidates)

- [ ] **Format / align Markdown tables:** Align Markdown tables (column widths, pipes, and alignment markers) via toolbar/menu button, configurable keyboard shortcut, and editor context-menu items **"Format table"** (table at cursor) and **"Format all tables"** (entire file). (Requested by Andrei, 2026-12-27)
- [ ] **Editor line numbers gutter:** Show IDE-style line numbers along the left gutter in edit mode (respecting active Day/Night theme colors, with a toggle option in Preferences if needed). (Requested by Andrei, 2026-12-27)
- [ ] **Centered editor text column (wire `Limit editor width`):** Wire the existing Preferences settings (`editor/widthLimited` and `editor/maximumWidth`, currently saved in `Preferences` but unused by `Editor`) so that when enabled, the editor centers the text column horizontally with symmetric margins on wide/fullscreen windows (and stays compatible with the planned line-numbers gutter and window resize). (Requested by Andrei, 2026-12-27)
- [ ] **Preferences audit (dead / unwired settings):** Audit every setting in `Preferences` / `PreferencesDialog` to find controls that are saved to `settings.ini` but have no effect in `Editor`, `PreviewWidget`, or `MainWindow`; either wire them up properly or remove dead UI controls so Preferences stays honest. (Requested by Andrei, 2026-12-27)
- [ ] **Investigate occasional typing lag (Vim and normal mode):** Andrei noticed intermittent ~1 s input freezes while typing in Vim mode (possibly normal mode too), where keystrokes appear in a burst. Profile UI-thread stalls during typing (preview re-render / WebView2 update debounce, syntax highlighter, word-count updates, FakeVim event handling) and eliminate input latency. (Reported by Andrei, 2026-12-27)
- [ ] **Smooth scrolling:** Make scrolling smoother in editor and preview (currently feels jerky/choppy). (Reported by Andrei, 2026-12-27)
- [ ] **Eliminate white flash on preview re-render:** When editing a file, the preview pane flashes white before applying dark/theme styles; fix by updating DOM in place (e.g., replacing `#content` via JS instead of full page reload) and matching WebView2 background color to the active theme. (Reported by Andrei, 2026-12-27)
- [ ] **Preserve preview scroll position while editing:** Editing currently resets the preview pane back to the top of the file so the right pane no longer shows the area being edited; preserve scroll position / keep preview synced to the edited section across updates. (Reported by Andrei, 2026-12-27)
- [ ] **Show Vim command line in Minimal/Zen mode:** Keep the bottom Vim command/status input bar (`:`, `/`, pending keystrokes, mode indicator) visible at the bottom in Minimal/Zen mode when Vim mode is active (currently hidden along with the status bar). (Reported by Andrei, 2026-12-27)
