// swift-tools-version: 5.9

import PackageDescription

// Keep in step with CMakeLists.txt and the modules in src/Lexers.cpp.
let lexers = [
    "Asm", "Bash", "Batch", "Caml", "Cmake", "CoffeeScript", "CPP", "CSS", "D", "Dart", "Diff",
    "Erlang", "Fortran", "FSharp", "GDScript", "Haskell", "HTML", "JSON", "Julia", "LaTeX",
    "Lisp", "Lua", "Make", "Markdown", "Nim", "Null", "Pascal", "Perl", "PowerShell", "Props",
    "Python", "R", "Ruby", "Rust", "TCL", "TOML", "VB", "Verilog", "VHDL", "YAML", "Zig",
]

let lexlib = [
    "Accessor", "CharacterCategory", "CharacterSet", "DefaultLexer", "InList", "LexAccessor",
    "LexerBase", "LexerModule", "LexerSimple", "PropSetSimple", "StyleContext", "WordList",
]

// tree-sitter: the runtime as its amalgamated source, and the grammars' generated parsers and
// external scanners. Keep in step with CMakeLists.txt.
let treeSitter = [
    "third_party/tree-sitter/lib/src/lib.c",
    "third_party/tree-sitter-typescript/typescript/src/parser.c",
    "third_party/tree-sitter-typescript/typescript/src/scanner.c",
    "third_party/tree-sitter-typescript/tsx/src/parser.c",
    "third_party/tree-sitter-typescript/tsx/src/scanner.c",
    "third_party/tree-sitter-javascript/src/parser.c",
    "third_party/tree-sitter-javascript/src/scanner.c",
]

let libraryFiles: [String] = [
    "src/CApi.cpp",
    "src/Document.cpp",
    "src/Highlighter.cpp",
    "src/IdentifierRoles.cpp",
    "src/Lexers.cpp",
    "src/LocalsQueries.cpp",
    "src/SyntaxDefinition.cpp",
    "src/SyntaxTree.cpp",
    "src/Tokens.cpp",
    "src/TreeLexer.cpp",
]
let lexlibFiles: [String] = lexlib.map { "third_party/lexilla/lexlib/\($0).cxx" }
let lexerFiles: [String] = lexers.map { "third_party/lexilla/lexers/Lex\($0).cxx" }
// Lexers this project patches, built from src/lexers instead of Lexilla's copy.
let patchedLexerFiles: [String] = ["src/lexers/LexSQL.cxx"]
let sources: [String] = libraryFiles + treeSitter + lexlibFiles + lexerFiles + patchedLexerFiles

let package = Package(
    name: "KetPlusSyntax",
    products: [
        .library(name: "KetPlusSyntax", targets: ["KetPlusSyntax"]),
    ],
    targets: [
        .target(
            name: "KetPlusSyntax",
            path: ".",
            sources: sources,
            publicHeadersPath: "capi",
            cSettings: [
                .headerSearchPath("third_party/tree-sitter/lib/include"),
                .headerSearchPath("third_party/tree-sitter/lib/src"),
                // The shared TypeScript scanner header includes `tree_sitter/parser.h`, which
                // is the same file in both TypeScript dialects.
                .headerSearchPath("third_party/tree-sitter-typescript/typescript/src"),
            ],
            cxxSettings: [
                .headerSearchPath("include"),
                .headerSearchPath("src"),
                .headerSearchPath("third_party/lexilla/include"),
                .headerSearchPath("third_party/lexilla/lexlib"),
                .headerSearchPath("third_party/scintilla-include"),
                .headerSearchPath("third_party/tree-sitter/lib/include"),
            ]
        ),
    ],
    cxxLanguageStandard: .cxx17
)
