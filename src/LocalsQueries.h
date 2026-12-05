#pragma once

#include <string>
#include <string_view>

namespace ketplus::syntax {

// The locals query source for a grammar of treeGrammarForPath().
[[nodiscard]] std::string localsQuery(std::string_view grammar);

} // namespace ketplus::syntax
