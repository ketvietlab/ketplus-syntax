#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace ketplus::syntax {

// What a stretch of code is, whatever the theme. Each app gives these its own colours: the
// desktop from its palette roles, the phone from the design's syntax variables.
enum class Token : std::uint8_t {
    plain = 0,
    keyword,
    string,
    number,
    type,
    comment,
    attribute,
    danger,
    added,     // diff additions (the desktop's positive colour)
    changed,   // diff changes (the desktop's warning colour)
    strong,    // markdown strong text (the desktop's main text colour)
    secondary, // markdown emphasis, CSS identifiers, YAML text (the desktop's secondary text)
    // Words that declare or qualify something (`const`, `function`, `class`, `static`), where a
    // syntax tells them apart from control keywords (`if`, `return`, `import`). Added last, so
    // the values above keep their numbers; a caller that does not know it can show a keyword.
    declaration,
    // Identifiers placed by their neighbours (identifierStyle in Lexers.h). Before these
    // existed such identifiers were plain, so a caller that does not know them shows plain text.
    function, // calls and definitions
    property, // members after `.` or `->`
    constant, // ALL_CAPS names
    // A parameter and its uses, where a tree-sitter grammar resolves them. Before it existed
    // these were plain, so a caller that does not know it shows plain text.
    parameter,
};

inline constexpr int tokenCount = static_cast<int>(Token::parameter) + 1;

struct TokenStyle final {
    Token token = Token::plain;
    bool bold = false;
    bool italic = false;

    friend constexpr bool operator==(const TokenStyle& left, const TokenStyle& right) {
        return left.token == right.token && left.bold == right.bold && left.italic == right.italic;
    }
    friend constexpr bool operator!=(const TokenStyle& left, const TokenStyle& right) {
        return !(left == right);
    }
};

// Every style of one lexer, indexed by style number. Lives as long as the program.
using TokenStyles = std::array<TokenStyle, 256>;
[[nodiscard]] const TokenStyles& tokenStyles(std::string_view lexerName);

// How a Lexilla style of the named lexer is shown. Styles the table does not name are plain.
[[nodiscard]] TokenStyle tokenStyle(std::string_view lexerName, int style);

} // namespace ketplus::syntax
