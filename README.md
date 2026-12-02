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

## Installing

Each release's `kode-plugin-markdown-<version>-macos-arm64.zip` (GitHub
Releases) holds a `markdown/` folder. Kode will install it from Settings >
Plugins; until then, unzip it and run
`Kode --plugin-folder <unzipped>/markdown`. Needs a Kode with SDK 1.4.

## Building

Against Kode's plugin SDK: the `KodeSdk-<version>-macos-arm64.tar.xz` of a
Kode release (`tools/fetch-sdk.sh <folder>` downloads the newest that fits
the manifest's `sdk`, with `gh`), or a Kode build's `sdk/` folder.

```sh
git submodule update --init
cmake -B build -G Ninja -DCMAKE_PREFIX_PATH=/opt/Qt/6.12.0/macos -DCMAKE_BUILD_TYPE=Debug \
  -DKodeSdk_DIR=../kode/build/Qt_6_12_0_for_macOS_Debug/sdk
cmake --build build
ctest --test-dir build --output-on-failure
cmake --build build --target package-plugin   # build/kode-plugin-markdown-<version>-macos-arm64.zip
```

## Running

```sh
../kode/build/Qt_6_12_0_for_macOS_Debug/Kode.app/Contents/MacOS/Kode --plugin-folder "$PWD/build/plugin" README.md
```

## Releasing

Set `version` in `kode-plugin.json`, then tag it (`git tag v0.1.0 && git
push origin v0.1.0`): `.github/workflows/release.yml` builds, tests and
publishes the zip and its SHA-256 on a GitHub Release.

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
- `tools/fetch-sdk.sh`: Kode's SDK from its releases, for CI.
- `.github/workflows/`: `ci.yml` (build, tests, qmllint, the zip as an
  artifact) and `release.yml` (a `v*` tag: the zip on a GitHub Release).
- `docs/images/live-preview.png`: the README's image, of `docs/demo/Notes.md`
  opened in Kode with this plugin (`--plugin-folder build/plugin`).
