# AGENTS.md

Guidance for AI agents working in this repository.

- Kode Markdown is a plugin for Kode (`../kode`). It follows Kode's
  `AGENTS.md` rules: C++23 and Qt 6.12, Kode's C++ rules (no raw owning
  pointers, no `shared_ptr`, no exceptions, brace initialization, Qt's
  integer types, `std::ranges`), `.clang-tidy` clean, qmllint clean, and
  the formatting of Kode's `tools/format-code.sh` (`.clang-format`,
  `.qmlformat.ini`). Respond in Portuguese; code, comments and commits are
  in English. Never add AI attribution trailers to commits.
- It sees only Kode's SDK (`Kode.Sdk`, `<Kode/Sdk/…>`), never Kode's own
  modules. Something it needs from Kode goes into the SDK first, in
  `../kode/sdk`.
- `README.md` describes the layout. Build and test as it says. Lint with
  `cmake --build build --target all_qmllint` and `clang-tidy -p build
  --config-file=.clang-tidy --extra-arg=-isysroot$(xcrun --show-sdk-path)
  <file>`.
- Looks are computed for the whole text after each edit, on the GUI
  thread. Keep `lookLines()` linear in the text's size, with no
  per-character allocation.
- Math and Mermaid are drawn by `Renderer` in a hidden `WKWebView`, made
  only while a drawing is missing and closed once idle; the drawings are
  cached as files. Never keep the page alive or draw on every keystroke.
