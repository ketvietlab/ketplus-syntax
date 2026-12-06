#pragma once

#include <ILexer.h>

#include <string>
#include <string_view>
#include <vector>

namespace ketplus::syntax {

// A read-only UTF-8 text for a lexer to style in one pass, answering the lexer the way a
// Scintilla document does: CR, LF and CR+LF end lines, and malformed UTF-8 reads byte by byte.
class Document final : public Scintilla::IDocument {
  public:
    explicit Document(std::string_view text);
    Document(const Document&) = delete;
    Document& operator=(const Document&) = delete;
    virtual ~Document() = default;

    [[nodiscard]] const std::vector<unsigned char>& styles() const noexcept { return styles_; }
    // Where the next style byte goes, as Scintilla's end styled.
    [[nodiscard]] Sci_Position endStyled() const noexcept { return endStyled_; }

    int SCI_METHOD Version() const override;
    void SCI_METHOD SetErrorStatus(int status) override;
    Sci_Position SCI_METHOD Length() const override;
    void SCI_METHOD GetCharRange(char* buffer, Sci_Position position,
                                 Sci_Position lengthRetrieve) const override;
    char SCI_METHOD StyleAt(Sci_Position position) const override;
    Sci_Position SCI_METHOD LineFromPosition(Sci_Position position) const override;
    Sci_Position SCI_METHOD LineStart(Sci_Position line) const override;
    int SCI_METHOD GetLevel(Sci_Position line) const override;
    int SCI_METHOD SetLevel(Sci_Position line, int level) override;
    int SCI_METHOD GetLineState(Sci_Position line) const override;
    int SCI_METHOD SetLineState(Sci_Position line, int state) override;
    void SCI_METHOD StartStyling(Sci_Position position) override;
    bool SCI_METHOD SetStyleFor(Sci_Position length, char style) override;
    bool SCI_METHOD SetStyles(Sci_Position length, const char* styles) override;
    void SCI_METHOD DecorationSetCurrentIndicator(int indicator) override;
    void SCI_METHOD DecorationFillRange(Sci_Position position, int value,
                                        Sci_Position fillLength) override;
    void SCI_METHOD ChangeLexerState(Sci_Position start, Sci_Position end) override;
    int SCI_METHOD CodePage() const override;
    bool SCI_METHOD IsDBCSLeadByte(char ch) const override;
    const char* SCI_METHOD BufferPointer() override;
    int SCI_METHOD GetLineIndentation(Sci_Position line) override;
    Sci_Position SCI_METHOD LineEnd(Sci_Position line) const override;
    Sci_Position SCI_METHOD GetRelativePosition(Sci_Position positionStart,
                                                Sci_Position characterOffset) const override;
    int SCI_METHOD GetCharacterAndWidth(Sci_Position position, Sci_Position* pWidth) const override;

  private:
    [[nodiscard]] Sci_Position lineCount() const noexcept;
    [[nodiscard]] Sci_Position length() const noexcept;
    [[nodiscard]] Sci_Position previousPosition(Sci_Position position) const noexcept;

    std::string text_;
    std::vector<unsigned char> styles_;
    std::vector<Sci_Position> lineStarts_;
    std::vector<int> lineStates_;
    std::vector<int> levels_;
    Sci_Position endStyled_ = 0;
};

} // namespace ketplus::syntax
