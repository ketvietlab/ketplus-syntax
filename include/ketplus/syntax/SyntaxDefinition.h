#pragma once

#include <array>
#include <cstddef>
#include <string_view>
#include <vector>

namespace ketplus::syntax {

inline constexpr std::size_t keywordSetCount = 6;

// Which Lexilla lexer reads a language, and the keyword sets it is given.
struct SyntaxDefinition final {
    const char* name;
    const char* lexer;
    std::array<const char*, keywordSetCount> keywordSets;
    // Whether the cpp lexer's identifiers are told apart by their neighbours: calls and
    // definitions as functions, members as properties, PascalCase as types, ALL_CAPS as
    // constants (identifierStyle in Lexers.h).
    bool identifierRoles = false;
};

struct SyntaxChoice final {
    const char* name;
    const char* displayName;
};

struct LexerProperty final {
    const char* key;
    const char* value;
};

[[nodiscard]] const SyntaxDefinition& definitionForPath(std::string_view filePath);
[[nodiscard]] const SyntaxDefinition* definitionByName(std::string_view name);
// Languages users can pick manually, sorted by display name.
[[nodiscard]] const std::vector<SyntaxChoice>& choices();
// The name itself when it is not a known syntax.
[[nodiscard]] std::string_view displayName(std::string_view name);
// Lexer properties the syntax needs beyond its keyword sets.
[[nodiscard]] std::vector<LexerProperty> lexerProperties(const SyntaxDefinition& definition);

} // namespace ketplus::syntax
