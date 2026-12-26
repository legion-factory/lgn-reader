# Backlog

Future ideas approved by Andrei.

## Completed in v0.2.0

- [x] **Windows taskbar icon fix:** Embedded multi-size `lgnreader.ico` (16/24/32/48/64/128/256 px) directly on the `LgnReader` executable target via `resources/windown3000.rc`, set `SetCurrentProcessExplicitAppUserModelID(L"LegionFactory.LgnReader")`, and added CI verification for `RT_GROUP_ICON` / `RT_ICON`.
- [x] **Window chrome theme inheritance:** Menu bar, dropdown menus, toolbar (with dynamically re-tinted icons), status bar, and splitter inherit colors from the active editor color scheme in both dark and light themes.
- [x] **Easter egg theme inheritance + Blueprint Robo-Octopus SVG:** Terminal easter egg inherits active theme colors and occasionally reveals the approved monochrome blueprint robo-octopus SVG perched on the bottom-right corner (`EasterEgg/mascot=auto|always|never`).
- [x] **Day / Night theme switcher:** Configurable Day & Night editor/preview pairs in Preferences & `settings.ini`, customizable shortcut (`Ctrl+Shift+T`), and CLI flag `--theme day|night`.
- [x] **Optional Vim-lite editor mode:** Normal / Insert / Visual / Visual-Line modes, core motions & edits, search hooks, block cursor, status-bar indicator, Preferences toggle, and `ctest` unit tests.
- [x] **Windows WebView2 build (`-DWINDOWN_USE_WEBVIEW2=ON`):** Lightweight Windows preview build replacing bundled QtWebEngine.

## Future Ideas

- Check back after v0.2.0 testing for v0.3.0 scope.
