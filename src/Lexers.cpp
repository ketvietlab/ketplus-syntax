#include "ketplus/syntax/Lexers.h"

#include <ILexer.h>
#include <Scintilla.h>

#include "IdentifierRoles.h"
#include "LexerModule.h"
#include "TreeLexer.h"

#include <cstddef>

using Lexilla::LexerModule;

extern const LexerModule lmAsm;
extern const LexerModule lmBash;
extern const LexerModule lmBatch;
extern const LexerModule lmCaml;
extern const LexerModule lmCmake;
extern const LexerModule lmCoffeeScript;
extern const LexerModule lmCPP;
extern const LexerModule lmCss;
extern const LexerModule lmD;
extern const LexerModule lmDart;
extern const LexerModule lmDiff;
extern const LexerModule lmErlang;
extern const LexerModule lmFortran;
extern const LexerModule lmFSharp;
extern const LexerModule lmGDScript;
extern const LexerModule lmHaskell;
extern const LexerModule lmHTML;
extern const LexerModule lmJSON;
extern const LexerModule lmJulia;
extern const LexerModule lmLatex;
extern const LexerModule lmLISP;
extern const LexerModule lmLua;
extern const LexerModule lmMake;
extern const LexerModule lmMarkdown;
extern const LexerModule lmNim;
extern const LexerModule lmNull;
extern const LexerModule lmPascal;
extern const LexerModule lmPerl;
extern const LexerModule lmPHPSCRIPT;
extern const LexerModule lmPowerShell;
extern const LexerModule lmProps;
extern const LexerModule lmPython;
extern const LexerModule lmR;
extern const LexerModule lmRuby;
extern const LexerModule lmRust;
extern const LexerModule lmSQL;
extern const LexerModule lmTCL;
extern const LexerModule lmTOML;
extern const LexerModule lmVB;
extern const LexerModule lmVerilog;
extern const LexerModule lmVHDL;
extern const LexerModule lmXML;
extern const LexerModule lmYAML;
extern const LexerModule lmZig;

namespace ketplus::syntax {
namespace {

const LexerModule* const modules[] = {
    &lmAsm,  &lmBash, &lmBatch,  &lmCaml,   &lmCmake,     &lmCoffeeScript, &lmCPP,      &lmCss,
    &lmD,    &lmDart, &lmDiff,   &lmErlang, &lmFortran,   &lmFSharp,       &lmGDScript, &lmHaskell,
    &lmHTML, &lmJSON, &lmJulia,  &lmLatex,  &lmLISP,      &lmLua,          &lmMake,     &lmMarkdown,
    &lmNim,  &lmNull, &lmPascal, &lmPerl,   &lmPHPSCRIPT, &lmPowerShell,   &lmProps,    &lmPython,
    &lmR,    &lmRuby, &lmRust,   &lmSQL,    &lmTCL,       &lmTOML,         &lmVB,       &lmVerilog,
    &lmVHDL, &lmXML,  &lmYAML,   &lmZig,
};

} // namespace

Scintilla::ILexer5* createLexer(const std::string_view lexerName) {
    for (const LexerModule* module : modules) {
        if (module->languageName != nullptr && lexerName == module->languageName) {
            return module->Create();
        }
    }
    return nullptr;
}

Scintilla::ILexer5* createLexer(const SyntaxDefinition& definition) {
    Scintilla::ILexer5* lexer = createLexer(definition.lexer);
    if (lexer == nullptr) {
        return nullptr;
    }
    for (std::size_t index = 0; index < definition.keywordSets.size(); ++index) {
        const char* keywords = definition.keywordSets[index];
        lexer->WordListSet(static_cast<int>(index), keywords == nullptr ? "" : keywords);
    }
    for (const LexerProperty& property : lexerProperties(definition)) {
        lexer->PropertySet(property.key, property.value);
    }
    return definition.identifierRoles ? withIdentifierRoles(lexer) : lexer;
}

Scintilla::ILexer5* createLexer(const SyntaxDefinition& definition,
                                const std::string_view grammar) {
    Scintilla::ILexer5* lexer = createLexer(definition);
    return grammar.empty() ? lexer : withSyntaxTree(lexer, grammar);
}

SyntaxTree* syntaxTreeOf(Scintilla::ILexer5* lexer) {
    return lexer == nullptr
               ? nullptr
               : static_cast<SyntaxTree*>(lexer->PrivateCall(syntaxTreePrivateCall, nullptr));
}

} // namespace ketplus::syntax
