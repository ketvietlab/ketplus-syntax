#include "KetPlusSyntax.h"

#include "ketplus/syntax/Highlighter.h"

#include <cstdlib>
#include <limits>

using namespace ketplus::syntax;

static_assert(static_cast<int>(Token::keyword) == KPSyntaxTokenKeyword);
static_assert(static_cast<int>(Token::attribute) == KPSyntaxTokenAttribute);
static_assert(static_cast<int>(Token::secondary) == KPSyntaxTokenSecondary);
static_assert(static_cast<int>(Token::parameter) == KPSyntaxTokenParameter);

extern "C" const char* kp_syntax_name_for_path(const char* path) {
    return definitionForPath(path == nullptr ? "" : path).name;
}

extern "C" int kp_syntax_highlight(const char* syntax, const char* text, const size_t length,
                                   KPSyntaxRun** runs, size_t* count) {
    if (runs == nullptr || count == nullptr) {
        return 1;
    }
    *runs = nullptr;
    *count = 0;
    const SyntaxDefinition* definition = definitionByName(syntax == nullptr ? "" : syntax);
    if (definition == nullptr || (text == nullptr && length > 0) ||
        length > std::numeric_limits<uint32_t>::max()) {
        return 1;
    }
    try {
        const std::vector<TokenRun> found = highlight(*definition, {text, length});
        if (found.empty()) {
            return 0;
        }
        auto* copied = static_cast<KPSyntaxRun*>(std::malloc(found.size() * sizeof(KPSyntaxRun)));
        if (copied == nullptr) {
            return 1;
        }
        for (std::size_t index = 0; index < found.size(); ++index) {
            const TokenRun& run = found[index];
            copied[index] = {static_cast<uint32_t>(run.start), static_cast<uint32_t>(run.length),
                             static_cast<uint8_t>(run.style.token),
                             static_cast<uint8_t>((run.style.bold ? KPSyntaxFlagBold : 0) |
                                                  (run.style.italic ? KPSyntaxFlagItalic : 0))};
        }
        *runs = copied;
        *count = found.size();
        return 0;
    } catch (...) {
        return 1;
    }
}

extern "C" void kp_syntax_runs_free(KPSyntaxRun* runs) { std::free(runs); }
