#include "Document.h"

#include <Scintilla.h>

#include <algorithm>
#include <cstring>
#include <utility>

namespace ketplus::syntax {
namespace {

constexpr bool isTrailByte(const unsigned char ch) noexcept {
    return ch >= 0x80 && ch < 0xC0;
}

// The code point and byte width of the well-formed UTF-8 sequence at the start of `bytes`, or
// width 0 when it is not one: truncated, overlong, a surrogate or past U+10FFFF.
struct Decoded final {
    int character = 0;
    int width = 0;
};

Decoded decodeUTF8(const unsigned char* bytes, const std::size_t available) noexcept {
    const unsigned char lead = bytes[0];
    if (lead < 0x80) {
        return {lead, 1};
    }
    int width = 0;
    int character = 0;
    if (lead >= 0xC2 && lead <= 0xDF) {
        width = 2;
        character = lead & 0x1F;
    } else if (lead >= 0xE0 && lead <= 0xEF) {
        width = 3;
        character = lead & 0x0F;
    } else if (lead >= 0xF0 && lead <= 0xF4) {
        width = 4;
        character = lead & 0x07;
    } else {
        return {};
    }
    if (available < static_cast<std::size_t>(width)) {
        return {};
    }
    for (int index = 1; index < width; ++index) {
        if (!isTrailByte(bytes[index])) {
            return {};
        }
        character = (character << 6) | (bytes[index] & 0x3F);
    }
    const bool overlong = (width == 3 && character < 0x800) || (width == 4 && character < 0x10000);
    const bool surrogate = character >= 0xD800 && character <= 0xDFFF;
    if (overlong || surrogate || character > 0x10FFFF) {
        return {};
    }
    return {character, width};
}

} // namespace

Document::Document(const std::string_view text)
    : text_(text), styles_(text.size(), 0) {
    lineStarts_.push_back(0);
    for (std::size_t position = 0; position < text_.size(); ++position) {
        const char ch = text_[position];
        if (ch == '\n' ||
            (ch == '\r' && (position + 1 == text_.size() || text_[position + 1] != '\n'))) {
            lineStarts_.push_back(static_cast<Sci_Position>(position + 1));
        }
    }
    lineStates_.assign(lineStarts_.size() + 1, 0);
    levels_.assign(lineStarts_.size() + 1, SC_FOLDLEVELBASE);
}

Sci_Position Document::lineCount() const noexcept {
    return static_cast<Sci_Position>(lineStarts_.size());
}

Sci_Position Document::length() const noexcept {
    return static_cast<Sci_Position>(text_.size());
}

int SCI_METHOD Document::Version() const {
    return Scintilla::dvRelease4;
}

void SCI_METHOD Document::SetErrorStatus(int) {}

Sci_Position SCI_METHOD Document::Length() const {
    return length();
}

void SCI_METHOD Document::GetCharRange(char* buffer, const Sci_Position position,
                                       const Sci_Position lengthRetrieve) const {
    if (buffer == nullptr || lengthRetrieve <= 0) {
        return;
    }
    const Sci_Position start = std::clamp<Sci_Position>(position, 0, length());
    const Sci_Position end = std::clamp<Sci_Position>(position + lengthRetrieve, start, length());
    std::memcpy(buffer, text_.data() + start, static_cast<std::size_t>(end - start));
    if (end - start < lengthRetrieve) {
        std::memset(buffer + (end - start), 0, static_cast<std::size_t>(lengthRetrieve - (end - start)));
    }
}

char SCI_METHOD Document::StyleAt(const Sci_Position position) const {
    if (position < 0 || position >= length()) {
        return 0;
    }
    return static_cast<char>(styles_[static_cast<std::size_t>(position)]);
}

Sci_Position SCI_METHOD Document::LineFromPosition(const Sci_Position position) const {
    if (position <= 0) {
        return 0;
    }
    const auto after = std::upper_bound(lineStarts_.begin(), lineStarts_.end(), position);
    return static_cast<Sci_Position>(after - lineStarts_.begin()) - 1;
}

Sci_Position SCI_METHOD Document::LineStart(const Sci_Position line) const {
    if (line <= 0) {
        return 0;
    }
    if (line >= lineCount()) {
        return length();
    }
    return lineStarts_[static_cast<std::size_t>(line)];
}

Sci_Position SCI_METHOD Document::LineEnd(const Sci_Position line) const {
    if (line >= lineCount() - 1) {
        return length();
    }
    Sci_Position position = LineStart(line + 1);
    const Sci_Position start = LineStart(line);
    if (position > start && text_[static_cast<std::size_t>(position - 1)] == '\n') {
        --position;
    }
    if (position > start && text_[static_cast<std::size_t>(position - 1)] == '\r') {
        --position;
    }
    return position;
}

int SCI_METHOD Document::GetLevel(const Sci_Position line) const {
    if (line < 0 || line >= static_cast<Sci_Position>(levels_.size())) {
        return SC_FOLDLEVELBASE;
    }
    return levels_[static_cast<std::size_t>(line)];
}

int SCI_METHOD Document::SetLevel(const Sci_Position line, const int level) {
    if (line < 0 || line >= static_cast<Sci_Position>(levels_.size())) {
        return SC_FOLDLEVELBASE;
    }
    return std::exchange(levels_[static_cast<std::size_t>(line)], level);
}

int SCI_METHOD Document::GetLineState(const Sci_Position line) const {
    if (line < 0 || line >= static_cast<Sci_Position>(lineStates_.size())) {
        return 0;
    }
    return lineStates_[static_cast<std::size_t>(line)];
}

int SCI_METHOD Document::SetLineState(const Sci_Position line, const int state) {
    if (line < 0 || line >= static_cast<Sci_Position>(lineStates_.size())) {
        return 0;
    }
    return std::exchange(lineStates_[static_cast<std::size_t>(line)], state);
}

void SCI_METHOD Document::StartStyling(const Sci_Position position) {
    endStyled_ = std::clamp<Sci_Position>(position, 0, length());
}

bool SCI_METHOD Document::SetStyleFor(const Sci_Position lengthStyle, const char style) {
    if (lengthStyle <= 0) {
        return true;
    }
    const Sci_Position end = std::min(endStyled_ + lengthStyle, length());
    std::fill(styles_.begin() + endStyled_, styles_.begin() + end,
              static_cast<unsigned char>(style));
    endStyled_ = end;
    return true;
}

bool SCI_METHOD Document::SetStyles(const Sci_Position lengthStyles, const char* styles) {
    if (styles == nullptr || lengthStyles <= 0) {
        return true;
    }
    const Sci_Position end = std::min(endStyled_ + lengthStyles, length());
    std::memcpy(styles_.data() + endStyled_, styles, static_cast<std::size_t>(end - endStyled_));
    endStyled_ = end;
    return true;
}

void SCI_METHOD Document::DecorationSetCurrentIndicator(int) {}

void SCI_METHOD Document::DecorationFillRange(Sci_Position, int, Sci_Position) {}

void SCI_METHOD Document::ChangeLexerState(Sci_Position, Sci_Position) {}

int SCI_METHOD Document::CodePage() const {
    return SC_CP_UTF8;
}

bool SCI_METHOD Document::IsDBCSLeadByte(char) const {
    return false;
}

const char* SCI_METHOD Document::BufferPointer() {
    return text_.c_str();
}

int SCI_METHOD Document::GetLineIndentation(const Sci_Position line) {
    constexpr int tabWidth = 8;
    int indent = 0;
    for (Sci_Position position = LineStart(line); position < LineEnd(line); ++position) {
        const char ch = text_[static_cast<std::size_t>(position)];
        if (ch == ' ') {
            ++indent;
        } else if (ch == '\t') {
            indent = (indent / tabWidth + 1) * tabWidth;
        } else {
            break;
        }
    }
    return indent;
}

int SCI_METHOD Document::GetCharacterAndWidth(const Sci_Position position,
                                              Sci_Position* pWidth) const {
    if (position < 0 || position >= length()) {
        if (pWidth != nullptr) {
            *pWidth = 1;
        }
        return 0;
    }
    const auto* bytes = reinterpret_cast<const unsigned char*>(text_.data()) + position;
    const Decoded decoded = decodeUTF8(bytes, static_cast<std::size_t>(length() - position));
    if (pWidth != nullptr) {
        *pWidth = decoded.width == 0 ? 1 : decoded.width;
    }
    // Scintilla reports a malformed byte as a lone low surrogate, which no text contains.
    return decoded.width == 0 ? 0xDC80 + bytes[0] : decoded.character;
}

Sci_Position Document::previousPosition(const Sci_Position position) const noexcept {
    const auto* bytes = reinterpret_cast<const unsigned char*>(text_.data());
    for (Sci_Position start = position - 1; start >= 0 && start >= position - 4; --start) {
        if (!isTrailByte(bytes[start])) {
            const Decoded decoded =
                decodeUTF8(bytes + start, static_cast<std::size_t>(length() - start));
            return decoded.width == position - start ? start : position - 1;
        }
    }
    return position - 1;
}

Sci_Position SCI_METHOD Document::GetRelativePosition(const Sci_Position positionStart,
                                                      Sci_Position characterOffset) const {
    Sci_Position position = positionStart;
    while (characterOffset > 0) {
        if (position >= length()) {
            return -1;
        }
        Sci_Position width = 1;
        GetCharacterAndWidth(position, &width);
        position += width;
        --characterOffset;
    }
    while (characterOffset < 0) {
        if (position <= 0) {
            return -1;
        }
        position = previousPosition(position);
        ++characterOffset;
    }
    return position;
}

} // namespace ketplus::syntax
