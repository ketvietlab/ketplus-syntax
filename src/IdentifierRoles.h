#pragma once

namespace Scintilla {
class ILexer5;
}

namespace ketplus::syntax {

// Wraps a cpp lexer so identifiers it can place by their neighbours get their own styles
// (identifierStyle in Lexers.h). Takes ownership of the lexer; null stays null.
[[nodiscard]] Scintilla::ILexer5* withIdentifierRoles(Scintilla::ILexer5* lexer);

} // namespace ketplus::syntax
