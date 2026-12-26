# Third-Party Notices

LgnReader itself is licensed under the **GNU General Public License v3.0 (GPL-3.0)** — see [`LICENSE/lgnreader.txt`](LICENSE/lgnreader.txt).

LgnReader builds upon and includes the following third-party open-source projects, whose copyright notices and licenses are preserved below and in the [`LICENSE/`](LICENSE/) directory.

---

## WinDown 3000 (MIT License)

- **Upstream:** <https://github.com/andrewhofmann/WinDown3000>
- **Fork with `Document::startNew()` fix:** <https://github.com/danielwjohnston/WinDown3000>
- **License:** MIT License (see [`LICENSE/windown3000.txt`](LICENSE/windown3000.txt))

```text
MIT License

Copyright (c) 2026 Andrew Hofmann
Copyright (c) 2026 danielwjohnston (contributors)

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

WinDown 3000 is based on **MacDown 3000** by Schuyler Erle and **MacDown** by Tzu-ping Chung (see [`LICENSE/macdown.txt`](LICENSE/macdown.txt)).

---

## FakeVim (GPL-3.0 / LGPL-2.1)

- **Upstream:** <https://github.com/hluk/FakeVim> (standalone extraction of Qt Creator's FakeVim plugin)
- **Vendored Commit:** `ff1bfec13154917cceb5e9dfd4021a038c78e59d`
- **Vendored Path:** `third_party/fakevim/`
- **Copyright:** Copyright (C) 2016 The Qt Company Ltd. and Lukas Holecek (`hluk`)
- **License:** `GPL-3.0-only WITH Qt-GPL-exception-1.0` (source files `fakevimhandler.*`, `fakevimactions.*`), with repository license files `LICENSE.LGPL` / `LGPL_EXCEPTION.TXT` preserved in [`LICENSE/fakevim-lgpl.txt`](LICENSE/fakevim-lgpl.txt) and [`LICENSE/fakevim-lgpl-exception.txt`](LICENSE/fakevim-lgpl-exception.txt).

---

## Other Bundled Libraries & Assets

Additional upstream and bundled component licenses (including Hoedown, Mermaid, Viz.js/Graphviz, Prism, PEG Markdown Highlight, and Qt 6 runtime libraries) are preserved in the [`LICENSE/`](LICENSE/) directory.
