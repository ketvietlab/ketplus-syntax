cmake_minimum_required(VERSION 3.21)

project(ketplus_syntax VERSION 0.1.0 LANGUAGES C CXX)

if(PROJECT_IS_TOP_LEVEL)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
endif()

option(KETPLUS_SYNTAX_BUILD_TESTS "Build the ketplus-syntax tests" ${PROJECT_IS_TOP_LEVEL})
option(KETPLUS_SYNTAX_BUILD_TOOLS "Build the ketplus-syntax command line tools" ${PROJECT_IS_TOP_LEVEL})

set(lexilla_dir "${CMAKE_CURRENT_SOURCE_DIR}/third_party/lexilla")
if(NOT EXISTS "${lexilla_dir}/lexlib/LexerModule.h")
    message(FATAL_ERROR "Lexilla is missing; run: git submodule update --init")
endif()

# Keep in step with Package.swift and the modules in src/Lexers.cpp: the lexers a
# SyntaxDefinition can name, and no others.
set(ketplus_syntax_lexers
    Asm Bash Batch Caml Cmake CoffeeScript CPP CSS D Dart Diff Erlang Fortran FSharp GDScript
    Haskell HTML JSON Julia LaTeX Lisp Lua Make Markdown Nim Null Pascal Perl PowerShell Props
    Python R Ruby Rust TCL TOML VB Verilog VHDL YAML Zig
)
list(TRANSFORM ketplus_syntax_lexers REPLACE "(.+)" "${lexilla_dir}/lexers/Lex\\1.cxx")
# Lexers this project patches, built from src/lexers instead of Lexilla's copy.
list(APPEND ketplus_syntax_lexers "${CMAKE_CURRENT_SOURCE_DIR}/src/lexers/LexSQL.cxx")
file(GLOB ketplus_syntax_lexlib CONFIGURE_DEPENDS "${lexilla_dir}/lexlib/*.cxx")

# tree-sitter: the runtime as its single amalgamated source, and the grammars' generated parsers
# and external scanners. Keep in step with Package.swift.
set(tree_sitter_dir "${CMAKE_CURRENT_SOURCE_DIR}/third_party/tree-sitter")
set(tree_sitter_typescript_dir "${CMAKE_CURRENT_SOURCE_DIR}/third_party/tree-sitter-typescript")
set(tree_sitter_javascript_dir "${CMAKE_CURRENT_SOURCE_DIR}/third_party/tree-sitter-javascript")
foreach(required "${tree_sitter_dir}/lib/src/lib.c"
                 "${tree_sitter_typescript_dir}/typescript/src/parser.c"
                 "${tree_sitter_javascript_dir}/src/parser.c")
    if(NOT EXISTS "${required}")
        message(FATAL_ERROR "tree-sitter is missing; run: git submodule update --init")
    endif()
endforeach()
add_library(ketplus_syntax_tree_sitter STATIC
    "${tree_sitter_dir}/lib/src/lib.c"
    "${tree_sitter_typescript_dir}/typescript/src/parser.c"
    "${tree_sitter_typescript_dir}/typescript/src/scanner.c"
    "${tree_sitter_typescript_dir}/tsx/src/parser.c"
    "${tree_sitter_typescript_dir}/tsx/src/scanner.c"
    "${tree_sitter_javascript_dir}/src/parser.c"
    "${tree_sitter_javascript_dir}/src/scanner.c"
)
# The shared TypeScript scanner header includes `tree_sitter/parser.h` from each grammar's src.
foreach(dialect typescript tsx)
    set_source_files_properties("${tree_sitter_typescript_dir}/${dialect}/src/scanner.c"
        PROPERTIES INCLUDE_DIRECTORIES "${tree_sitter_typescript_dir}/${dialect}/src")
endforeach()
target_include_directories(ketplus_syntax_tree_sitter
    PUBLIC "${tree_sitter_dir}/lib/include"
    PRIVATE "${tree_sitter_dir}/lib/src"
)
set_target_properties(ketplus_syntax_tree_sitter PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED ON
    POSITION_INDEPENDENT_CODE ON
)
if(MSVC)
    target_compile_options(ketplus_syntax_tree_sitter PRIVATE /wd4244 /wd4267)
else()
    target_compile_options(ketplus_syntax_tree_sitter PRIVATE -w)
endif()

add_library(ketplus_syntax STATIC
    src/CApi.cpp
    src/Document.cpp
    src/Highlighter.cpp
    src/IdentifierRoles.cpp
    src/Lexers.cpp
    src/LocalsQueries.cpp
    src/SyntaxDefinition.cpp
    src/SyntaxTree.cpp
    src/Tokens.cpp
    src/TreeLexer.cpp
    ${ketplus_syntax_lexlib}
    ${ketplus_syntax_lexers}
)
add_library(ketplus::syntax ALIAS ketplus_syntax)
target_compile_features(ketplus_syntax PUBLIC cxx_std_17)
target_include_directories(ketplus_syntax
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/capi"
        # Lexer style numbers and the lexer interface, which callers hand to Scintilla.
        "${lexilla_dir}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/scintilla-include"
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${lexilla_dir}/lexlib"
)
target_compile_definitions(ketplus_syntax PRIVATE _CRT_SECURE_NO_DEPRECATE=1)
target_link_libraries(ketplus_syntax PRIVATE ketplus_syntax_tree_sitter)
set_target_properties(ketplus_syntax PROPERTIES POSITION_INDEPENDENT_CODE ON)

if(KETPLUS_SYNTAX_BUILD_TOOLS)
    add_executable(ketplus-syntax-html tools/SyntaxHtml.cpp)
    target_link_libraries(ketplus-syntax-html PRIVATE ketplus::syntax)
endif()

if(KETPLUS_SYNTAX_BUILD_TESTS)
    enable_testing()
    add_executable(ketplus_syntax_tests tests/SyntaxTests.cpp)
    target_link_libraries(ketplus_syntax_tests PRIVATE ketplus::syntax)
    add_test(NAME ketplus_syntax_tests COMMAND ketplus_syntax_tests)
    add_executable(ketplus_syntax_tree_tests tests/SyntaxTreeTests.cpp)
    target_link_libraries(ketplus_syntax_tree_tests PRIVATE ketplus::syntax)
    target_include_directories(ketplus_syntax_tree_tests PRIVATE src)
    add_test(NAME ketplus_syntax_tree_tests COMMAND ketplus_syntax_tree_tests)
endif()
