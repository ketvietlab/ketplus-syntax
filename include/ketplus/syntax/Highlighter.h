#pragma once

#include "ketplus/syntax/SyntaxDefinition.h"
#include "ketplus/syntax/Tokens.h"

#include <cstddef>
#include <string_view>
#include <vector>

namespace ketplus::syntax {

// A stretch of UTF-8 text, in bytes, that shows as one token. It starts and ends on character
// boundaries.
struct TokenRun final {
    std::size_t start = 0;
    std::size_t length = 0;
    TokenStyle style;
};

// The Lexilla style of every byte once the syntax's lexer has styled the whole text, as the
// desktop editor's document holds them.
// With a tree-sitter `grammar` (treeGrammarForPath in SyntaxTree.h), parameters are styled too.
[[nodiscard]] std::vector<unsigned char> styleBytes(const SyntaxDefinition& definition,
                                                    std::string_view text,
                                                    std::string_view grammar = {});

// The text's tokens other than plain ones, in order.
[[nodiscard]] std::vector<TokenRun> highlight(const SyntaxDefinition& definition,
                                              std::string_view text, std::string_view grammar = {});

} // namespace ketplus::syntax
