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
- **Syntax trees** (`SyntaxTree`): a tree-sitter parse of a TypeScript, TSX or JavaScript buffer
  (`treeGrammarForPath`), updated incrementally. Its locals queries resolve a name to its
  definition in the same file, for hover (`definitionAt`: the declaration as written, the
  comments above it and its type annotation) and for colouring (`localReferences`).
  `createLexer(definition, grammar)` keeps one per Scintilla document and styles parameters and
  their uses (`identifierStyle::parameter`, token `parameter`); the editor reaches the tree with
  `syntaxTreeOf`.
- **Module summaries** (`moduleSummary`, `summarizeModule`): what other files can import from a
  module, read from its top-level statements: each export with its declaration as written and
  the comments above it, re-exports (`export … from`, `export *`, imported names exported
  again) and imports. `importAt` names the import a binding (or `ns.member` of a namespace
  import) under the cursor comes from. KétPlus stores summaries for cross-file hover.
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

- Lexilla: `third_party/lexilla` submodule. `src/lexers` holds the lexers this project patches,
  built in place of Lexilla's copy; each says what it changes. When Lexilla moves, carry the
  change to the new copy or drop the file once upstream has it.
- tree-sitter `v0.27.2` and its TypeScript (`v0.23.2`) and JavaScript (`v0.25.0`) grammars:
  shallow submodules in `third_party/`. Only the runtime's `lib/src/lib.c` and each grammar's
  generated `parser.c` and `scanner.c` are compiled. The locals queries in
  `src/LocalsQueries.cpp` are written here, from the grammars' MIT `queries/locals.scm`.
- Scintilla: only the lexer interface headers (`ILexer.h`, `Sci_Position.h`, `Scintilla.h`) in
  `third_party/scintilla-include`, from the Scintilla release the desktop editor is built with.
  Upgrade them together.

## License

MPL-2.0. Lexilla (also `src/lexers`) and Scintilla are under their own license (`third_party/*/License.txt`);
tree-sitter and its grammars are MIT (`third_party/tree-sitter*/LICENSE`). Ship their notices with
binaries.
