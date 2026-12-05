#pragma once

#include <ILexer.h>

namespace ketplus::syntax {

// A lexer that hands everything to an inner lexer it owns. Subclasses override Lex (or another
// call) to add a pass after the inner lexer's.
class ForwardingLexer : public Scintilla::ILexer5 {
  public:
    explicit ForwardingLexer(Scintilla::ILexer5* inner) : inner_(inner) {}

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

  protected:
    virtual ~ForwardingLexer() = default;
    Scintilla::ILexer5* inner_;
};

} // namespace ketplus::syntax
