#include "IdentifierRoles.h"

#include "ketplus/syntax/Lexers.h"

#include <ILexer.h>
#include <SciLexer.h>

#include <algorithm>
#include <array>
#include <string>
#include <string_view>

namespace ketplus::syntax {
namespace {

// How far before and after the restyled range the pass reads to see an identifier's
// neighbours. Lexilla restyles from a line start, so this only has to reach the previous word.
constexpr Sci_Position contextBytes = 256;

constexpr bool isWordByte(const char ch) noexcept {
    const auto byte = static_cast<unsigned char>(ch);
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') ||
           (byte >= '0' && byte <= '9') || byte == '_' || byte == '$' || byte >= 0x80;
}

constexpr bool isSpaceByte(const char ch) noexcept {
    return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == '\f' || ch == '\v';
}

bool isOneOf(const std::string_view word, const std::initializer_list<std::string_view> words) {
    return std::find(words.begin(), words.end(), word) != words.end();
}

bool isAllCaps(const std::string_view word) {
    bool letter = false;
    for (const char ch : word) {
        if (ch >= 'a' && ch <= 'z') {
            return false;
        }
        letter = letter || (ch >= 'A' && ch <= 'Z');
    }
    return letter && word.size() > 1;
}

bool isPascalCase(const std::string_view word) {
    return !word.empty() && word.front() >= 'A' && word.front() <= 'Z' &&
           std::any_of(word.begin(), word.end(),
                       [](const char ch) { return ch >= 'a' && ch <= 'z'; });
}

// `text` holds the document from `origin`; [start, end) is one identifier.
int classify(const std::string_view text, const Sci_Position origin, const Sci_Position start,
             const Sci_Position end) {
    const auto at = [&](const Sci_Position position) {
        return position >= origin && position < origin + static_cast<Sci_Position>(text.size())
                   ? text[static_cast<std::size_t>(position - origin)]
                   : '\0';
    };
    const std::string_view word = text.substr(static_cast<std::size_t>(start - origin),
                                              static_cast<std::size_t>(end - start));

    Sci_Position before = start - 1;
    while (isSpaceByte(at(before))) {
        --before;
    }
    const char previous = at(before);
    Sci_Position wordStart = before;
    while (isWordByte(at(wordStart))) {
        --wordStart;
    }
    const std::string_view previousWord =
        before >= origin && isWordByte(previous)
            ? text.substr(static_cast<std::size_t>(wordStart + 1 - origin),
                          static_cast<std::size_t>(before - wordStart))
            : std::string_view{};

    Sci_Position after = end;
    while (isSpaceByte(at(after))) {
        ++after;
    }
    const char next = at(after);

    if (isOneOf(previousWord, {"class", "interface", "struct", "enum", "extends", "implements",
                               "new", "instanceof", "type", "trait"})) {
        return identifierStyle::type;
    }
    if (isOneOf(previousWord, {"function", "func", "fun", "def"}) || next == '(') {
        return identifierStyle::function;
    }
    // `a.b` and `a?.b`, but not a spread or range (`...b`, `a..b`); `a->b` in C and C++.
    const bool member =
        (previous == '.' && at(before - 1) != '.') || (previous == '>' && at(before - 1) == '-');
    if (member) {
        return identifierStyle::property;
    }
    if (isAllCaps(word)) {
        return identifierStyle::constant;
    }
    if (isPascalCase(word)) {
        return identifierStyle::type;
    }
    return SCE_C_IDENTIFIER;
}

void refine(Scintilla::IDocument* document, const Sci_PositionU startPos,
            const Sci_Position lengthDoc) {
    const auto start = static_cast<Sci_Position>(startPos);
    const Sci_Position end = std::min(start + lengthDoc, document->Length());
    if (end <= start) {
        return;
    }
    const Sci_Position origin = std::max<Sci_Position>(0, start - contextBytes);
    const Sci_Position limit = std::min(document->Length(), end + contextBytes);
    std::string text(static_cast<std::size_t>(limit - origin), '\0');
    document->GetCharRange(text.data(), origin, limit - origin);

    std::string styles(static_cast<std::size_t>(end - start), '\0');
    for (Sci_Position position = start; position < end; ++position) {
        styles[static_cast<std::size_t>(position - start)] = document->StyleAt(position);
    }
    bool changed = false;
    for (Sci_Position position = start; position < end;) {
        if (styles[static_cast<std::size_t>(position - start)] != SCE_C_IDENTIFIER) {
            ++position;
            continue;
        }
        Sci_Position wordEnd = position;
        while (wordEnd < end &&
               styles[static_cast<std::size_t>(wordEnd - start)] == SCE_C_IDENTIFIER) {
            ++wordEnd;
        }
        const int style = classify(text, origin, position, wordEnd);
        if (style != SCE_C_IDENTIFIER) {
            std::fill(styles.begin() + (position - start), styles.begin() + (wordEnd - start),
                      static_cast<char>(style));
            changed = true;
        }
        position = wordEnd;
    }
    if (changed) {
        document->StartStyling(start);
        document->SetStyles(end - start, styles.data());
    }
}

class IdentifierRoleLexer final : public Scintilla::ILexer5 {
  public:
    explicit IdentifierRoleLexer(Scintilla::ILexer5* inner) : inner_(inner) {}

    int SCI_METHOD Version() const override { return inner_->Version(); }
    void SCI_METHOD Release() override {
        inner_->Release();
        delete this;
    }
    const char* SCI_METHOD PropertyNames() override { return inner_->PropertyNames(); }
    int SCI_METHOD PropertyType(const char* name) override { return inner_->PropertyType(name); }
    const char* SCI_METHOD DescribeProperty(const char* name) override {
        return inner_->DescribeProperty(name);
    }
    Sci_Position SCI_METHOD PropertySet(const char* key, const char* val) override {
        return inner_->PropertySet(key, val);
    }
    const char* SCI_METHOD DescribeWordListSets() override {
        return inner_->DescribeWordListSets();
    }
    Sci_Position SCI_METHOD WordListSet(int n, const char* wl) override {
        return inner_->WordListSet(n, wl);
    }
    void SCI_METHOD Lex(Sci_PositionU startPos, Sci_Position lengthDoc, int initStyle,
                        Scintilla::IDocument* pAccess) override {
        inner_->Lex(startPos, lengthDoc, initStyle, pAccess);
        refine(pAccess, startPos, lengthDoc);
    }
    void SCI_METHOD Fold(Sci_PositionU startPos, Sci_Position lengthDoc, int initStyle,
                         Scintilla::IDocument* pAccess) override {
        inner_->Fold(startPos, lengthDoc, initStyle, pAccess);
    }
    void* SCI_METHOD PrivateCall(int operation, void* pointer) override {
        return inner_->PrivateCall(operation, pointer);
    }
    int SCI_METHOD LineEndTypesSupported() override { return inner_->LineEndTypesSupported(); }
    int SCI_METHOD AllocateSubStyles(int styleBase, int numberStyles) override {
        return inner_->AllocateSubStyles(styleBase, numberStyles);
    }
    int SCI_METHOD SubStylesStart(int styleBase) override {
        return inner_->SubStylesStart(styleBase);
    }
    int SCI_METHOD SubStylesLength(int styleBase) override {
        return inner_->SubStylesLength(styleBase);
    }
    int SCI_METHOD StyleFromSubStyle(int subStyle) override {
        return inner_->StyleFromSubStyle(subStyle);
    }
    int SCI_METHOD PrimaryStyleFromStyle(int style) override {
        return inner_->PrimaryStyleFromStyle(style);
    }
    void SCI_METHOD FreeSubStyles() override { inner_->FreeSubStyles(); }
    void SCI_METHOD SetIdentifiers(int style, const char* identifiers) override {
        inner_->SetIdentifiers(style, identifiers);
    }
    int SCI_METHOD DistanceToSecondaryStyles() override {
        return inner_->DistanceToSecondaryStyles();
    }
    const char* SCI_METHOD GetSubStyleBases() override { return inner_->GetSubStyleBases(); }
    int SCI_METHOD NamedStyles() override { return inner_->NamedStyles(); }
    const char* SCI_METHOD NameOfStyle(int style) override { return inner_->NameOfStyle(style); }
    const char* SCI_METHOD TagsOfStyle(int style) override { return inner_->TagsOfStyle(style); }
    const char* SCI_METHOD DescriptionOfStyle(int style) override {
        return inner_->DescriptionOfStyle(style);
    }
    const char* SCI_METHOD GetName() override { return inner_->GetName(); }
    int SCI_METHOD GetIdentifier() override { return inner_->GetIdentifier(); }
    const char* SCI_METHOD PropertyGet(const char* key) override {
        return inner_->PropertyGet(key);
    }

  private:
    ~IdentifierRoleLexer() = default;
    Scintilla::ILexer5* inner_;
};

} // namespace

Scintilla::ILexer5* withIdentifierRoles(Scintilla::ILexer5* lexer) {
    return lexer == nullptr ? nullptr : new IdentifierRoleLexer(lexer);
}

} // namespace ketplus::syntax
