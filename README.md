# ketplus-syntax

Code highlighting shared by the KetPlus desktop editor and the KetPlus phone app, so a file
reads the same on both.

- **Which syntax** a path gets (`definitionForPath`), with its Lexilla lexer and keyword sets.
- **Lexers**: the Lexilla lexers those syntaxes name, and nothing else (`createLexer`).
- **Tokens**: what each lexer style is (keyword, string, comment, ...), with bold and italic
  (`tokenStyle`). Colours are not here: each app maps tokens to its own theme. `declaration`
  (`const`, `function`, `class`, `static`) is apart from `keyword` only where a syntax fills the
  declaration set (JavaScript / TypeScript); an app without a colour for it shows a keyword.
  `function`, `property` and `constant` mark identifiers the cpp lexer cannot tell apart
  on its own: in C-family syntaxes (`identifierRoles`), a pass after Lexilla gives calls and
  definitions, members after `.` / `->`, PascalCase and ALL_CAPS names their own styles
  (`identifierStyle`). An app without colours for them shows plain text, as before.
- **Highlighting** a whole UTF-8 text in one pass, for views that are not a Scintilla editor
  (`highlight`, or `kp_syntax_highlight` from C and Swift).

The desktop editor keeps styling through Scintilla and takes its syntax, lexer and token table
from here; the phone lexes with `highlight`, which answers the lexer the way a Scintilla
document does.

## Using it

CMake:

```cmake
add_subdirectory(ketplus-syntax)   # or FetchContent
target_link_libraries(app PRIVATE ketplus::syntax)
```

Swift Package Manager: depend on this repository and import `KetPlusSyntax` (the C interface in
`capi/KetPlusSyntax.h`).

## Building and testing

```sh
git submodule update --init
cmake -S . -B build && cmake --build build && ctest --test-dir build
swift build
```

`ketplus-syntax-html <file>` prints a file's lines as HTML with `tok-*` classes; design fixtures
are made with it so they show what the apps show.

## Pins

- Lexilla: `third_party/lexilla` submodule.
- Scintilla: only the lexer interface headers (`ILexer.h`, `Sci_Position.h`, `Scintilla.h`) in
  `third_party/scintilla-include`, from the Scintilla release the desktop editor is built with.
  Upgrade them together.

## License

MPL-2.0. Lexilla and Scintilla are under their own license (`third_party/*/License.txt`).
