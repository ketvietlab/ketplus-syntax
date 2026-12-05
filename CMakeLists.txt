cmake_minimum_required(VERSION 3.21)

project(ketplus_syntax VERSION 0.1.0 LANGUAGES CXX)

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
    Python R Ruby Rust SQL TCL TOML VB Verilog VHDL YAML Zig
)
list(TRANSFORM ketplus_syntax_lexers REPLACE "(.+)" "${lexilla_dir}/lexers/Lex\\1.cxx")
file(GLOB ketplus_syntax_lexlib CONFIGURE_DEPENDS "${lexilla_dir}/lexlib/*.cxx")

add_library(ketplus_syntax STATIC
    src/CApi.cpp
    src/Document.cpp
    src/Highlighter.cpp
    src/IdentifierRoles.cpp
    src/Lexers.cpp
    src/SyntaxDefinition.cpp
    src/Tokens.cpp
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
endif()
