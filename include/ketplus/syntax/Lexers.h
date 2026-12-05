#pragma once

#include "ketplus/syntax/SyntaxDefinition.h"

#include <string_view>

namespace Scintilla {
class ILexer5;
}

namespace ketplus::syntax {

// The lexers this library carries, by Lexilla name ("cpp", "python", "null", ...): exactly the
// ones a SyntaxDefinition can name. Null for any other name. The caller owns the lexer and
// releases it, or hands it to Scintilla, which does.
[[nodiscard]] Scintilla::ILexer5* createLexer(std::string_view lexerName);

// Styles the identifier pass gives cpp-lexer identifiers in syntaxes with identifierRoles.
// Lexilla's cpp lexer leaves these numbers unused; every other identifier keeps
// SCE_C_IDENTIFIER.
namespace identifierStyle {
inline constexpr int function = 40; // `name(`, `function name`, `fun name`
inline constexpr int property = 41; // `object.name`, `object->name`
inline constexpr int constant = 42; // ALL_CAPS
inline constexpr int type = 43;     // PascalCase, `class Name`, `new Name`
// A parameter and its uses inside its function, where a tree-sitter grammar resolves them
// (createLexer with a grammar).
inline constexpr int parameter = 44;
} // namespace identifierStyle

// A lexer for the syntax with its keyword sets and properties applied.
[[nodiscard]] Scintilla::ILexer5* createLexer(const SyntaxDefinition& definition);

// The same, also keeping a tree-sitter tree of the document for `grammar`
// (treeGrammarForPath in SyntaxTree.h) when the library has it. The tree styles parameters
// apart from other identifiers and answers hover; syntaxTreeOf() returns it.
[[nodiscard]] Scintilla::ILexer5* createLexer(const SyntaxDefinition& definition,
                                              std::string_view grammar);

class SyntaxTree;
// What Scintilla's SCI_PRIVATELEXERCALL passes to reach the tree: call it with this operation
// and the lexer returns its SyntaxTree, or null.
inline constexpr int syntaxTreePrivateCall = 0x4b50;
// The tree a lexer from createLexer(definition, grammar) keeps; null for any other lexer.
[[nodiscard]] SyntaxTree* syntaxTreeOf(Scintilla::ILexer5* lexer);

} // namespace ketplus::syntax
