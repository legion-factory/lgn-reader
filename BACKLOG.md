# Backlog

Future ideas approved by Andrei. Not part of the current 0.1.0 fix set.

## v0.2.0

- Optional Vim-lite editor mode: Normal / Insert / Visual, core motions and edits, status bar indicator, toggleable in Preferences.

## Visual polish

- Subtle, non-distracting robot watermark or icon in the background. Which artwork to use will be discussed later with Andrei.
- Custom artwork on the hidden-panes cyberpunk easter egg screen. Design TBD with Andrei.
- Terminal easter egg pattern for Lgn\* apps: when both panes are hidden, show a terminal with commands, for example:

```text
legion@lgn-reader:~$ status
> restore --editor
> restore --preview
> restore --all
```

  Include live shortcut hints. This is the signature pattern for future Lgn\* apps.

## Themes

- Terminal easter egg inherits colors (background, foreground, accents) from the active editor color scheme.
- Day/Night theme switcher: configurable day theme and night theme pair in Preferences and `settings.ini`, a quick toggle hotkey, and a CLI flag (for example `--theme day|night`).

## Size optimization

- Evaluate a Windows WebView2 build (`-DWINDOWN_USE_WEBVIEW2=ON`) as a lightweight (~15–20 MB) alternative to bundled QtWebEngine.

## Bugs

- Windows taskbar icon mismatch: the window title bar shows the custom `LgnReader` icon, while the Windows taskbar shows a generic document icon. Next step: verify that the Windows `.rc` icon resource (`IDI_ICON1 ICON ...`) is compiled and linked into `LgnReader.exe` under the MSVC CMake build, and make sure `install.ps1` sets `IconLocation` on `LgnReader.lnk` explicitly.
