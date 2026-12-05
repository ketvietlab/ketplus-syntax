#pragma once

#include <string_view>

namespace Scintilla {
class ILexer5;
}

namespace ketplus::syntax {

// Wraps a lexer for a syntax with a tree-sitter grammar: the wrapper keeps a SyntaxTree of the
// document, reparsed when the lexer runs, and styles identifiers that resolve to a parameter
// with identifierStyle::parameter. Takes ownership of the lexer; null when either is unknown.
[[nodiscard]] Scintilla::ILexer5* withSyntaxTree(Scintilla::ILexer5* lexer,
                                                 std::string_view grammar);

} // namespace ketplus::syntax
