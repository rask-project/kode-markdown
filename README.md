# Kode Markdown

A [Kode](https://rask-project.github.io/kode/) plugin: Markdown formatted
as you write it, in the editor itself. No preview beside the text. Only the
line with the caret shows its syntax, and a formatting bar sits under the
split's bar.

![A Markdown document in Kode: the formatting bar, the icon centered, headings, emphasis, key caps, an alert, a task list, a table and a code block](docs/images/live-preview.png)

- **Live preview**: headings, **bold**, _italic_, ~~strikethrough~~,
  ==highlights==, `code`, links (⌘click opens them), images (local files; the bar's button picks
  one), HTML's tags (`<kbd>`, `<b>`, `<img>`, `align="center"`…),
  lists with bullets, task lists with checkboxes (a click toggles them),
  quotes and GitHub's alerts (`> [!NOTE]`), tables with aligned columns,
  fenced code blocks with their language's highlighting, rules,
  footnotes, wiki links (`[[Page]]`), super- and subscripts (`x^2^`,
  `H~2~O`), `$math$`, autolinks, and YAML/TOML front matter.
- **Formatting bar**: paragraph style (body, headings 1–6), bold,
  italic, strikethrough, highlight, code, superscript, subscript, bulleted,
  numbered and task lists, quote, link, image, table, code block, math,
  footnote, horizontal rule, and the eye to show the text as it is. Each
  action is one undo step.

The text stays plain Markdown. Kode's editor keeps everything else: undo,
search, multiple carets and the language server.

## Building

Kode's SDK comes from a Kode build until it is packaged (Kode's
`docs/PLUGINS.md`, stage P3). Build Kode first, in `../kode`:

```sh
git submodule update --init
cmake -B build -G Ninja -DCMAKE_PREFIX_PATH=/opt/Qt/6.12.0/macos -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

`KODE_DIR` and `KODE_BUILD_DIR` point to another Kode.

## Running

```sh
../kode/build/Qt_6_12_0_for_macOS_Debug/Kode.app/Contents/MacOS/Kode --plugin-folder "$PWD/build" README.md
```

## Layout

- `kode-plugin.json`: the manifest. It activates on Markdown, with a
  toolbar (`Toolbar`) and a presenter (`MarkdownPresenter`).
- `src/MarkdownLooks`: each line's look (`kode::sdk::LineLook`) from md4c
  (`external/md4c`, a submodule).
- `src/MarkdownPresenter`: the presenter. It parses the text again after
  each edit.
- `src/Editing`: the toolbar's edits, as pure functions of a text and its
  selection. `src/Formatting` (QML singleton) applies them to the view.
- `qml/Toolbar.qml`: the bar, with `Rask.Controls`' `BarButton`s.
- `tests/tst_markdown.cpp`: looks and edits.
- `docs/images/live-preview.png`: the README's image, of `docs/demo/Notes.md`
  opened in Kode with this plugin (`--plugin-folder build`).
