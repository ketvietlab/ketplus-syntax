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

// A lexer for the syntax with its keyword sets and properties applied.
[[nodiscard]] Scintilla::ILexer5* createLexer(const SyntaxDefinition& definition);

} // namespace ketplus::syntax
