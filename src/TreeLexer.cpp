#include "TreeLexer.h"

#include "ForwardingLexer.h"
#include "ketplus/syntax/Lexers.h"
#include "ketplus/syntax/SyntaxTree.h"

#include <SciLexer.h>

#include <algorithm>
#include <memory>
#include <string>

namespace ketplus::syntax {
namespace {

class TreeLexer final : public ForwardingLexer {
  public:
    TreeLexer(Scintilla::ILexer5* inner, std::unique_ptr<SyntaxTree> tree)
        : ForwardingLexer(inner), tree_(std::move(tree)) {}

    void SCI_METHOD Lex(Sci_PositionU startPos, Sci_Position lengthDoc, int initStyle,
                        Scintilla::IDocument* pAccess) override {
        inner_->Lex(startPos, lengthDoc, initStyle, pAccess);
        const Sci_Position length = pAccess->Length();
        text_.resize(static_cast<std::size_t>(length));
        if (length > 0)
            pAccess->GetCharRange(text_.data(), 0, length);
        const auto version = tree_->version();
        if (!tree_->update(text_))
            return;
        if (tree_->version() != version) {
            // Renaming a parameter changes how its function's body resolves.
            const ByteRange function = tree_->functionOfParameters(tree_->lastChange());
            if (!function.empty())
                pAccess->ChangeLexerState(static_cast<Sci_Position>(function.begin),
                                          static_cast<Sci_Position>(function.end));
        }
        const auto start = static_cast<std::size_t>(startPos);
        const auto end = std::min(
            start + static_cast<std::size_t>(std::max<Sci_Position>(0, lengthDoc)), text_.size());
        bool restyled = false;
        for (const LocalReference& reference : tree_->localReferences({start, end})) {
            if (reference.kind != LocalKind::parameter)
                continue;
            const auto from = std::max(reference.range.begin, start);
            const auto to = std::min(reference.range.end, end);
            if (from >= to || pAccess->StyleAt(static_cast<Sci_Position>(from)) != SCE_C_IDENTIFIER)
                continue;
            pAccess->StartStyling(static_cast<Sci_Position>(from));
            const std::string styles(to - from, char(identifierStyle::parameter));
            pAccess->SetStyles(static_cast<Sci_Position>(to - from), styles.data());
            restyled = true;
        }
        // Restyling a parameter moves the document's styled end back to that parameter. Return
        // it to the end of the lexed range, or every paint lexes the rest of its line again.
        if (restyled)
            pAccess->StartStyling(static_cast<Sci_Position>(end));
    }

    void* SCI_METHOD PrivateCall(int operation, void* pointer) override {
        if (operation == syntaxTreePrivateCall)
            return tree_.get();
        return inner_->PrivateCall(operation, pointer);
    }

  private:
    std::unique_ptr<SyntaxTree> tree_;
    std::string text_;
};

} // namespace

Scintilla::ILexer5* withSyntaxTree(Scintilla::ILexer5* lexer, const std::string_view grammar) {
    if (lexer == nullptr)
        return nullptr;
    auto tree = SyntaxTree::create(grammar);
    if (!tree)
        return lexer;
    return new TreeLexer(lexer, std::move(tree));
}

} // namespace ketplus::syntax
