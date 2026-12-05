#include "ketplus/syntax/Highlighter.h"

#include "Document.h"
#include "ketplus/syntax/Lexers.h"

#include <ILexer.h>

#include <memory>

namespace ketplus::syntax {
namespace {

struct LexerRelease final {
    void operator()(Scintilla::ILexer5* lexer) const noexcept { lexer->Release(); }
};

constexpr bool isTrailByte(const unsigned char ch) noexcept { return ch >= 0x80 && ch < 0xC0; }

} // namespace

std::vector<unsigned char> styleBytes(const SyntaxDefinition& definition,
                                      const std::string_view text, const std::string_view grammar) {
    Document document(text);
    const std::unique_ptr<Scintilla::ILexer5, LexerRelease> lexer(createLexer(definition, grammar));
    if (lexer != nullptr && document.Length() > 0) {
        lexer->Lex(0, document.Length(), 0, &document);
    }
    return document.styles();
}

std::vector<TokenRun> highlight(const SyntaxDefinition& definition, const std::string_view text,
                                const std::string_view grammar) {
    const std::vector<unsigned char> styles = styleBytes(definition, text, grammar);
    const TokenStyles& table = tokenStyles(definition.lexer);
    std::vector<TokenRun> runs;
    TokenRun current;
    for (std::size_t position = 0; position < styles.size(); ++position) {
        const TokenStyle style = table[styles[position]];
        // A lexer can change style inside a malformed or split character; keep it whole.
        if (position > 0 &&
            (style == current.style || isTrailByte(static_cast<unsigned char>(text[position])))) {
            ++current.length;
            continue;
        }
        if (current.length > 0 && current.style.token != Token::plain) {
            runs.push_back(current);
        }
        current = {position, 1, style};
    }
    if (current.length > 0 && current.style.token != Token::plain) {
        runs.push_back(current);
    }
    return runs;
}

} // namespace ketplus::syntax
