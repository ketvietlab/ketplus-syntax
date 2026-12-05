// swift-tools-version: 5.9

import PackageDescription

// Keep in step with CMakeLists.txt and the modules in src/Lexers.cpp.
let lexers = [
    "Asm", "Bash", "Batch", "Caml", "Cmake", "CoffeeScript", "CPP", "CSS", "D", "Dart", "Diff",
    "Erlang", "Fortran", "FSharp", "GDScript", "Haskell", "HTML", "JSON", "Julia", "LaTeX",
    "Lisp", "Lua", "Make", "Markdown", "Nim", "Null", "Pascal", "Perl", "PowerShell", "Props",
    "Python", "R", "Ruby", "Rust", "SQL", "TCL", "TOML", "VB", "Verilog", "VHDL", "YAML", "Zig",
]

let lexlib = [
    "Accessor", "CharacterCategory", "CharacterSet", "DefaultLexer", "InList", "LexAccessor",
    "LexerBase", "LexerModule", "LexerSimple", "PropSetSimple", "StyleContext", "WordList",
]

let package = Package(
    name: "KetPlusSyntax",
    products: [
        .library(name: "KetPlusSyntax", targets: ["KetPlusSyntax"]),
    ],
    targets: [
        .target(
            name: "KetPlusSyntax",
            path: ".",
            sources: [
                "src/CApi.cpp",
                "src/Document.cpp",
                "src/Highlighter.cpp",
                "src/IdentifierRoles.cpp",
                "src/Lexers.cpp",
                "src/SyntaxDefinition.cpp",
                "src/Tokens.cpp",
            ]
                + lexlib.map { "third_party/lexilla/lexlib/\($0).cxx" }
                + lexers.map { "third_party/lexilla/lexers/Lex\($0).cxx" },
            publicHeadersPath: "capi",
            cxxSettings: [
                .headerSearchPath("include"),
                .headerSearchPath("src"),
                .headerSearchPath("third_party/lexilla/include"),
                .headerSearchPath("third_party/lexilla/lexlib"),
                .headerSearchPath("third_party/scintilla-include"),
            ]
        ),
    ],
    cxxLanguageStandard: .cxx17
)
