#include "ketplus/syntax/Tokens.h"

#include "ketplus/syntax/Lexers.h"

#include <SciLexer.h>

#include <array>
#include <initializer_list>
#include <map>
#include <mutex>
#include <string>

namespace ketplus::syntax {
namespace {

// Which token each style of a lexer is. Ported from the desktop editor's lexer theme, which
// now reads it from here; a later rule for the same style wins, as it did there.
TokenStyles tableFor(const std::string_view lexer) {
    TokenStyles table{};
    const auto set = [&table](const std::initializer_list<int> styles, const Token token,
                              const bool bold = false, const bool italic = false) {
        for (const int style : styles) {
            table[static_cast<std::size_t>(style)] = {token, bold, italic};
        }
    };

    if (lexer == "cpp") {
        set({SCE_C_COMMENT, SCE_C_COMMENTLINE, SCE_C_COMMENTDOC, SCE_C_COMMENTLINEDOC,
             SCE_C_PREPROCESSORCOMMENT, SCE_C_PREPROCESSORCOMMENTDOC},
            Token::comment, false, true);
        set({SCE_C_NUMBER}, Token::number);
        set({SCE_C_WORD}, Token::keyword, true);
        set({SCE_C_STRING, SCE_C_CHARACTER, SCE_C_STRINGEOL, SCE_C_VERBATIM, SCE_C_REGEX,
             SCE_C_STRINGRAW, SCE_C_TRIPLEVERBATIM, SCE_C_HASHQUOTEDSTRING, SCE_C_USERLITERAL,
             SCE_C_ESCAPESEQUENCE},
            Token::string);
        set({SCE_C_PREPROCESSOR}, Token::attribute);
        set({SCE_C_WORD2}, Token::type, true);
        set({SCE_C_COMMENTDOCKEYWORD}, Token::keyword);
        set({SCE_C_COMMENTDOCKEYWORDERROR}, Token::danger);
        // The fourth keyword set: only syntaxes that split declarations from control keywords
        // fill it (JavaScript / TypeScript).
        set({SCE_C_GLOBALCLASS}, Token::declaration, true);
        // Identifiers the identifier pass places (syntaxes with identifierRoles).
        set({identifierStyle::function}, Token::function);
        set({identifierStyle::property}, Token::property);
        set({identifierStyle::constant}, Token::constant);
        set({identifierStyle::type}, Token::type);
        set({identifierStyle::parameter}, Token::parameter);
    } else if (lexer == "python") {
        set({SCE_P_COMMENTLINE, SCE_P_COMMENTBLOCK}, Token::comment, false, true);
        set({SCE_P_NUMBER}, Token::number);
        set({SCE_P_STRING, SCE_P_CHARACTER, SCE_P_TRIPLE, SCE_P_TRIPLEDOUBLE, SCE_P_STRINGEOL,
             SCE_P_FSTRING, SCE_P_FCHARACTER, SCE_P_FTRIPLE, SCE_P_FTRIPLEDOUBLE},
            Token::string);
        set({SCE_P_WORD, SCE_P_WORD2}, Token::keyword, true);
        set({SCE_P_CLASSNAME, SCE_P_DEFNAME}, Token::type, true);
        set({SCE_P_DECORATOR}, Token::attribute);
        set({SCE_P_ATTRIBUTE}, Token::type);
    } else if (lexer == "hypertext" || lexer == "xml" || lexer == "phpscript") {
        set({SCE_H_TAG, SCE_H_TAGEND, SCE_H_XMLSTART, SCE_H_XMLEND}, Token::keyword, true);
        set({SCE_H_ATTRIBUTE, SCE_H_ENTITY}, Token::type);
        set({SCE_H_DOUBLESTRING, SCE_H_SINGLESTRING, SCE_H_VALUE}, Token::string);
        set({SCE_H_COMMENT, SCE_H_XCCOMMENT, SCE_H_SGML_COMMENT}, Token::comment, false, true);
        set({SCE_H_NUMBER}, Token::number);
        set({SCE_H_TAGUNKNOWN, SCE_H_ATTRIBUTEUNKNOWN, SCE_H_SGML_ERROR}, Token::danger);
        set({SCE_HJ_COMMENT, SCE_HJ_COMMENTLINE, SCE_HJ_COMMENTDOC}, Token::comment, false, true);
        set({SCE_HJ_NUMBER}, Token::number);
        set({SCE_HJ_WORD, SCE_HJ_KEYWORD}, Token::keyword, true);
        set({SCE_HJ_DOUBLESTRING, SCE_HJ_SINGLESTRING, SCE_HJ_REGEX, SCE_HJ_TEMPLATELITERAL},
            Token::string);
        set({SCE_HPHP_COMMENT, SCE_HPHP_COMMENTLINE}, Token::comment, false, true);
        set({SCE_HPHP_WORD}, Token::keyword, true);
        set({SCE_HPHP_NUMBER}, Token::number);
        set({SCE_HPHP_HSTRING, SCE_HPHP_SIMPLESTRING, SCE_HPHP_HSTRING_VARIABLE}, Token::string);
        set({SCE_HPHP_VARIABLE, SCE_HPHP_COMPLEX_VARIABLE}, Token::attribute);
    } else if (lexer == "json") {
        set({SCE_JSON_NUMBER}, Token::number);
        set({SCE_JSON_STRING, SCE_JSON_URI, SCE_JSON_COMPACTIRI}, Token::string);
        set({SCE_JSON_PROPERTYNAME}, Token::keyword);
        set({SCE_JSON_LINECOMMENT, SCE_JSON_BLOCKCOMMENT}, Token::comment, false, true);
        set({SCE_JSON_KEYWORD, SCE_JSON_LDKEYWORD}, Token::keyword, true);
        set({SCE_JSON_STRINGEOL, SCE_JSON_ERROR}, Token::danger);
    } else if (lexer == "markdown") {
        set({SCE_MARKDOWN_HEADER1, SCE_MARKDOWN_HEADER2, SCE_MARKDOWN_HEADER3, SCE_MARKDOWN_HEADER4,
             SCE_MARKDOWN_HEADER5, SCE_MARKDOWN_HEADER6},
            Token::keyword, true);
        set({SCE_MARKDOWN_STRONG1, SCE_MARKDOWN_STRONG2}, Token::strong, true);
        set({SCE_MARKDOWN_EM1, SCE_MARKDOWN_EM2}, Token::secondary, false, true);
        set({SCE_MARKDOWN_CODE, SCE_MARKDOWN_CODE2, SCE_MARKDOWN_CODEBK}, Token::string);
        set({SCE_MARKDOWN_LINK}, Token::type);
        set({SCE_MARKDOWN_BLOCKQUOTE}, Token::comment, false, true);
        set({SCE_MARKDOWN_ULIST_ITEM, SCE_MARKDOWN_OLIST_ITEM}, Token::attribute);
    } else if (lexer == "rust") {
        set({SCE_RUST_COMMENTBLOCK, SCE_RUST_COMMENTLINE, SCE_RUST_COMMENTBLOCKDOC,
             SCE_RUST_COMMENTLINEDOC},
            Token::comment, false, true);
        set({SCE_RUST_NUMBER}, Token::number);
        set({SCE_RUST_WORD, SCE_RUST_WORD2, SCE_RUST_WORD3, SCE_RUST_WORD4, SCE_RUST_WORD5,
             SCE_RUST_WORD6, SCE_RUST_WORD7},
            Token::keyword, true);
        set({SCE_RUST_STRING, SCE_RUST_STRINGR, SCE_RUST_CHARACTER, SCE_RUST_BYTESTRING,
             SCE_RUST_BYTESTRINGR, SCE_RUST_BYTECHARACTER, SCE_RUST_CSTRING, SCE_RUST_CSTRINGR},
            Token::string);
        set({SCE_RUST_LIFETIME, SCE_RUST_MACRO}, Token::attribute);
        set({SCE_RUST_LEXERROR}, Token::danger);
    } else if (lexer == "css") {
        set({SCE_CSS_COMMENT}, Token::comment, false, true);
        set({SCE_CSS_TAG, SCE_CSS_CLASS, SCE_CSS_ID, SCE_CSS_ATTRIBUTE}, Token::keyword);
        set({SCE_CSS_PSEUDOCLASS, SCE_CSS_PSEUDOELEMENT, SCE_CSS_EXTENDED_PSEUDOCLASS,
             SCE_CSS_EXTENDED_PSEUDOELEMENT},
            Token::type);
        set({SCE_CSS_IDENTIFIER, SCE_CSS_IDENTIFIER2, SCE_CSS_IDENTIFIER3,
             SCE_CSS_EXTENDED_IDENTIFIER, SCE_CSS_VARIABLE},
            Token::secondary);
        set({SCE_CSS_DOUBLESTRING, SCE_CSS_SINGLESTRING}, Token::string);
        set({SCE_CSS_IMPORTANT, SCE_CSS_DIRECTIVE, SCE_CSS_GROUP_RULE}, Token::attribute, true);
        set({SCE_CSS_UNKNOWN_IDENTIFIER, SCE_CSS_UNKNOWN_PSEUDOCLASS}, Token::danger);
    } else if (lexer == "bash") {
        set({SCE_SH_COMMENTLINE}, Token::comment, false, true);
        set({SCE_SH_WORD}, Token::keyword, true);
        set({SCE_SH_NUMBER}, Token::number);
        set(

            {SCE_SH_STRING, SCE_SH_CHARACTER, SCE_SH_BACKTICKS, SCE_SH_HERE_DELIM, SCE_SH_HERE_Q},
            Token::string);
        set({SCE_SH_SCALAR, SCE_SH_PARAM}, Token::attribute);
        set({SCE_SH_ERROR}, Token::danger);
    } else if (lexer == "yaml") {
        set({SCE_YAML_COMMENT}, Token::comment, false, true);
        set({SCE_YAML_IDENTIFIER}, Token::keyword);
        set({SCE_YAML_DEFAULT, SCE_YAML_TEXT}, Token::secondary);
        set({SCE_YAML_KEYWORD}, Token::keyword, true);
        set({SCE_YAML_NUMBER}, Token::number);
        set({SCE_YAML_REFERENCE, SCE_YAML_DOCUMENT}, Token::string);
        set({SCE_YAML_ERROR}, Token::danger);
    } else if (lexer == "toml") {
        set({SCE_TOML_COMMENT}, Token::comment, false, true);
        set({SCE_TOML_IDENTIFIER, SCE_TOML_KEY, SCE_TOML_TABLE}, Token::keyword);
        set({SCE_TOML_KEYWORD}, Token::attribute, true);
        set({SCE_TOML_NUMBER, SCE_TOML_DATETIME}, Token::number);
        set({SCE_TOML_STRING_SQ, SCE_TOML_STRING_DQ, SCE_TOML_TRIPLE_STRING_SQ,
             SCE_TOML_TRIPLE_STRING_DQ, SCE_TOML_ESCAPECHAR},
            Token::string);
        set({SCE_TOML_ERROR, SCE_TOML_STRINGEOL}, Token::danger);
    } else if (lexer == "sql") {
        set(

            {SCE_SQL_COMMENT, SCE_SQL_COMMENTLINE, SCE_SQL_COMMENTDOC, SCE_SQL_COMMENTLINEDOC},
            Token::comment, false, true);
        set({SCE_SQL_NUMBER}, Token::number);
        set({SCE_SQL_WORD, SCE_SQL_WORD2}, Token::keyword, true);
        set({SCE_SQL_STRING, SCE_SQL_CHARACTER}, Token::string);
        set({SCE_SQL_QUOTEDIDENTIFIER}, Token::attribute);
        set({SCE_SQL_COMMENTDOCKEYWORDERROR}, Token::danger);
    } else if (lexer == "ruby") {
        set({SCE_RB_COMMENTLINE, SCE_RB_POD}, Token::comment, false, true);
        set({SCE_RB_WORD}, Token::keyword, true);
        set({SCE_RB_NUMBER}, Token::number);
        set({SCE_RB_STRING, SCE_RB_CHARACTER, SCE_RB_REGEX, SCE_RB_SYMBOL, SCE_RB_BACKTICKS,
             SCE_RB_HERE_Q, SCE_RB_HERE_QQ, SCE_RB_HERE_QX},
            Token::string);
        set({SCE_RB_CLASSNAME, SCE_RB_DEFNAME, SCE_RB_MODULE_NAME}, Token::type, true);
        set({SCE_RB_GLOBAL, SCE_RB_INSTANCE_VAR, SCE_RB_CLASS_VAR}, Token::attribute);
        set({SCE_RB_ERROR}, Token::danger);
    } else if (lexer == "lua") {
        set({SCE_LUA_COMMENT, SCE_LUA_COMMENTLINE, SCE_LUA_COMMENTDOC}, Token::comment, false,
            true);
        set({SCE_LUA_WORD}, Token::keyword, true);
        set({SCE_LUA_NUMBER}, Token::number);
        set({SCE_LUA_STRING, SCE_LUA_CHARACTER, SCE_LUA_LITERALSTRING}, Token::string);
        set({SCE_LUA_WORD2, SCE_LUA_WORD3, SCE_LUA_WORD4}, Token::type);
        set({SCE_LUA_STRINGEOL}, Token::danger);
    } else if (lexer == "dart") {
        set({SCE_DART_COMMENTLINE, SCE_DART_COMMENTLINEDOC, SCE_DART_COMMENTBLOCK,
             SCE_DART_COMMENTBLOCKDOC},
            Token::comment, false, true);
        set(

            {SCE_DART_KW_PRIMARY, SCE_DART_KW_SECONDARY, SCE_DART_KW_TERTIARY, SCE_DART_KW_TYPE},
            Token::keyword, true);
        set({SCE_DART_NUMBER}, Token::number);
        set({SCE_DART_STRING_SQ, SCE_DART_STRING_DQ, SCE_DART_TRIPLE_STRING_SQ,
             SCE_DART_TRIPLE_STRING_DQ, SCE_DART_RAWSTRING_SQ, SCE_DART_RAWSTRING_DQ,
             SCE_DART_ESCAPECHAR},
            Token::string);
        set({SCE_DART_METADATA}, Token::attribute);
        set({SCE_DART_STRINGEOL}, Token::danger);
    } else if (lexer == "zig") {
        set({SCE_ZIG_COMMENTLINE, SCE_ZIG_COMMENTLINEDOC, SCE_ZIG_COMMENTLINETOP}, Token::comment,
            false, true);
        set({SCE_ZIG_KW_PRIMARY, SCE_ZIG_KW_SECONDARY, SCE_ZIG_KW_TERTIARY, SCE_ZIG_KW_TYPE},
            Token::keyword, true);
        set({SCE_ZIG_NUMBER}, Token::number);
        set({SCE_ZIG_CHARACTER, SCE_ZIG_STRING, SCE_ZIG_MULTISTRING, SCE_ZIG_ESCAPECHAR},
            Token::string);
        set({SCE_ZIG_FUNCTION, SCE_ZIG_BUILTIN_FUNCTION}, Token::type);
        set({SCE_ZIG_STRINGEOL}, Token::danger);
    } else if (lexer == "props") {
        set({SCE_PROPS_COMMENT}, Token::comment, false, true);
        set({SCE_PROPS_SECTION}, Token::keyword, true);
        set({SCE_PROPS_KEY}, Token::type);
        set({SCE_PROPS_ASSIGNMENT}, Token::attribute);
        set({SCE_PROPS_DEFVAL}, Token::string);
    } else if (lexer == "diff") {
        set({SCE_DIFF_COMMENT, SCE_DIFF_COMMAND}, Token::comment);
        set({SCE_DIFF_HEADER, SCE_DIFF_POSITION}, Token::keyword, true);
        set({SCE_DIFF_ADDED, SCE_DIFF_PATCH_ADD}, Token::added);
        set({SCE_DIFF_DELETED, SCE_DIFF_PATCH_DELETE, SCE_DIFF_REMOVED_PATCH_ADD,
             SCE_DIFF_REMOVED_PATCH_DELETE},
            Token::danger);
        set({SCE_DIFF_CHANGED}, Token::changed);
    } else if (lexer == "makefile") {
        set({SCE_MAKE_COMMENT}, Token::comment, false, true);
        set({SCE_MAKE_PREPROCESSOR}, Token::attribute);
        set({SCE_MAKE_IDENTIFIER}, Token::type);
        set({SCE_MAKE_TARGET}, Token::keyword, true);
        set({SCE_MAKE_IDEOL}, Token::danger);
    } else if (lexer == "cmake") {
        set({SCE_CMAKE_COMMENT}, Token::comment, false, true);
        set({SCE_CMAKE_STRINGDQ, SCE_CMAKE_STRINGLQ, SCE_CMAKE_STRINGRQ, SCE_CMAKE_STRINGVAR},
            Token::string);
        set({SCE_CMAKE_COMMANDS, SCE_CMAKE_WHILEDEF, SCE_CMAKE_FOREACHDEF, SCE_CMAKE_IFDEFINEDEF,
             SCE_CMAKE_MACRODEF},
            Token::keyword, true);
        set({SCE_CMAKE_PARAMETERS}, Token::type);
        set({SCE_CMAKE_VARIABLE}, Token::attribute);
        set({SCE_CMAKE_NUMBER}, Token::number);
    } else if (lexer == "perl") {
        set({SCE_PL_COMMENTLINE, SCE_PL_POD, SCE_PL_POD_VERB}, Token::comment, false, true);
        set({SCE_PL_WORD}, Token::keyword, true);
        set({SCE_PL_NUMBER}, Token::number);
        set({SCE_PL_STRING, SCE_PL_CHARACTER, SCE_PL_STRING_Q, SCE_PL_STRING_QQ, SCE_PL_STRING_QW,
             SCE_PL_HERE_Q, SCE_PL_HERE_QQ, SCE_PL_BACKTICKS},
            Token::string);
        set({SCE_PL_SCALAR, SCE_PL_ARRAY, SCE_PL_HASH, SCE_PL_SYMBOLTABLE}, Token::attribute);
        set({SCE_PL_REGEX, SCE_PL_REGSUBST, SCE_PL_STRING_QR}, Token::type);
        set({SCE_PL_ERROR}, Token::danger);
    } else if (lexer == "r") {
        set({SCE_R_COMMENT}, Token::comment, false, true);
        set({SCE_R_KWORD, SCE_R_BASEKWORD}, Token::keyword, true);
        set({SCE_R_OTHERKWORD}, Token::type);
        set({SCE_R_NUMBER}, Token::number);
        set(

            {SCE_R_STRING, SCE_R_STRING2, SCE_R_RAWSTRING, SCE_R_RAWSTRING2, SCE_R_ESCAPESEQUENCE},
            Token::string);
        set({SCE_R_INFIX, SCE_R_BACKTICKS}, Token::attribute);
    } else if (lexer == "batch") {
        set({SCE_BAT_COMMENT}, Token::comment, false, true);
        set({SCE_BAT_WORD}, Token::keyword, true);
        set({SCE_BAT_LABEL}, Token::type, true);
        set({SCE_BAT_HIDE, SCE_BAT_COMMAND}, Token::type);
        set({SCE_BAT_IDENTIFIER}, Token::attribute);
    } else if (lexer == "powershell") {
        set({SCE_POWERSHELL_COMMENT, SCE_POWERSHELL_COMMENTSTREAM}, Token::comment, false, true);
        set({SCE_POWERSHELL_KEYWORD}, Token::keyword, true);
        set({SCE_POWERSHELL_CMDLET, SCE_POWERSHELL_ALIAS, SCE_POWERSHELL_FUNCTION}, Token::type);
        set({SCE_POWERSHELL_NUMBER}, Token::number);
        set({SCE_POWERSHELL_STRING, SCE_POWERSHELL_CHARACTER, SCE_POWERSHELL_HERE_STRING,
             SCE_POWERSHELL_HERE_CHARACTER},
            Token::string);
        set({SCE_POWERSHELL_VARIABLE}, Token::attribute);
    } else if (lexer == "haskell") {
        set(

            {SCE_HA_COMMENTLINE, SCE_HA_COMMENTBLOCK, SCE_HA_COMMENTBLOCK2, SCE_HA_COMMENTBLOCK3},
            Token::comment, false, true);
        set({SCE_HA_KEYWORD, SCE_HA_IMPORT}, Token::keyword, true);
        set({SCE_HA_NUMBER}, Token::number);
        set({SCE_HA_STRING, SCE_HA_CHARACTER}, Token::string);
        set({SCE_HA_CLASS, SCE_HA_MODULE, SCE_HA_CAPITAL, SCE_HA_DATA, SCE_HA_INSTANCE},
            Token::type);
        set({SCE_HA_PRAGMA, SCE_HA_PREPROCESSOR}, Token::attribute);
        set({SCE_HA_STRINGEOL}, Token::danger);
    } else if (lexer == "erlang") {
        set({SCE_ERLANG_COMMENT, SCE_ERLANG_COMMENT_FUNCTION, SCE_ERLANG_COMMENT_MODULE,
             SCE_ERLANG_COMMENT_DOC},
            Token::comment, false, true);
        set({SCE_ERLANG_KEYWORD}, Token::keyword, true);
        set({SCE_ERLANG_NUMBER}, Token::number);
        set({SCE_ERLANG_STRING, SCE_ERLANG_CHARACTER}, Token::string);
        set({SCE_ERLANG_FUNCTION_NAME, SCE_ERLANG_BIFS, SCE_ERLANG_MODULES}, Token::type);
        set({SCE_ERLANG_VARIABLE, SCE_ERLANG_MACRO, SCE_ERLANG_RECORD, SCE_ERLANG_PREPROC},
            Token::attribute);
        set({SCE_ERLANG_UNKNOWN}, Token::danger);
    } else if (lexer == "lisp") {
        set({SCE_LISP_COMMENT, SCE_LISP_MULTI_COMMENT}, Token::comment, false, true);
        set({SCE_LISP_KEYWORD, SCE_LISP_KEYWORD_KW}, Token::keyword, true);
        set({SCE_LISP_NUMBER}, Token::number);
        set({SCE_LISP_STRING}, Token::string);
        set({SCE_LISP_SYMBOL, SCE_LISP_SPECIAL}, Token::attribute);
        set({SCE_LISP_STRINGEOL}, Token::danger);
    } else if (lexer == "pascal") {
        set({SCE_PAS_COMMENT, SCE_PAS_COMMENT2, SCE_PAS_COMMENTLINE}, Token::comment, false, true);
        set({SCE_PAS_WORD}, Token::keyword, true);
        set({SCE_PAS_NUMBER, SCE_PAS_HEXNUMBER}, Token::number);
        set({SCE_PAS_STRING, SCE_PAS_CHARACTER, SCE_PAS_MULTILINESTRING}, Token::string);
        set({SCE_PAS_PREPROCESSOR, SCE_PAS_PREPROCESSOR2}, Token::attribute);
        set({SCE_PAS_STRINGEOL}, Token::danger);
    } else if (lexer == "fortran") {
        set({SCE_F_COMMENT}, Token::comment, false, true);
        set({SCE_F_WORD}, Token::keyword, true);
        set({SCE_F_WORD2, SCE_F_WORD3}, Token::type);
        set({SCE_F_NUMBER}, Token::number);
        set({SCE_F_STRING1, SCE_F_STRING2}, Token::string);
        set({SCE_F_PREPROCESSOR, SCE_F_LABEL}, Token::attribute);
        set({SCE_F_STRINGEOL}, Token::danger);
    } else if (lexer == "tcl") {
        set(

            {SCE_TCL_COMMENT, SCE_TCL_COMMENTLINE, SCE_TCL_COMMENT_BOX, SCE_TCL_BLOCK_COMMENT},
            Token::comment, false, true);
        set({SCE_TCL_WORD, SCE_TCL_WORD2, SCE_TCL_WORD3}, Token::keyword, true);
        set({SCE_TCL_NUMBER}, Token::number);
        set({SCE_TCL_IN_QUOTE, SCE_TCL_WORD_IN_QUOTE}, Token::string);
        set({SCE_TCL_SUBSTITUTION, SCE_TCL_SUB_BRACE}, Token::attribute);
        set({SCE_TCL_MODIFIER}, Token::type);
    } else if (lexer == "vb") {
        set({SCE_B_COMMENT, SCE_B_COMMENTBLOCK, SCE_B_DOCLINE, SCE_B_DOCBLOCK}, Token::comment,
            false, true);
        set({SCE_B_KEYWORD, SCE_B_KEYWORD2}, Token::keyword, true);
        set({SCE_B_KEYWORD3, SCE_B_KEYWORD4, SCE_B_CONSTANT}, Token::type);
        set({SCE_B_NUMBER, SCE_B_HEXNUMBER, SCE_B_BINNUMBER, SCE_B_DATE}, Token::type);
        set({SCE_B_STRING}, Token::string);
        set({SCE_B_PREPROCESSOR, SCE_B_LABEL}, Token::attribute);
        set({SCE_B_STRINGEOL, SCE_B_ERROR}, Token::danger);
    } else if (lexer == "d") {
        set({SCE_D_COMMENT, SCE_D_COMMENTLINE, SCE_D_COMMENTDOC, SCE_D_COMMENTNESTED,
             SCE_D_COMMENTLINEDOC},
            Token::comment, false, true);
        set({SCE_D_WORD}, Token::keyword, true);
        set({SCE_D_WORD2, SCE_D_WORD3, SCE_D_TYPEDEF}, Token::type);
        set({SCE_D_NUMBER}, Token::number);
        set({SCE_D_STRING, SCE_D_CHARACTER, SCE_D_STRINGB, SCE_D_STRINGR}, Token::string);
        set({SCE_D_STRINGEOL, SCE_D_COMMENTDOCKEYWORDERROR}, Token::danger);
    } else if (lexer == "julia") {
        set({SCE_JULIA_COMMENT, SCE_JULIA_DOCSTRING}, Token::comment, false, true);
        set({SCE_JULIA_KEYWORD1}, Token::keyword, true);
        set({SCE_JULIA_KEYWORD2, SCE_JULIA_KEYWORD3, SCE_JULIA_KEYWORD4, SCE_JULIA_TYPEANNOT},
            Token::type);
        set({SCE_JULIA_NUMBER}, Token::number);
        set({SCE_JULIA_STRING, SCE_JULIA_CHAR, SCE_JULIA_STRINGLITERAL, SCE_JULIA_COMMAND,
             SCE_JULIA_COMMANDLITERAL},
            Token::string);
        set({SCE_JULIA_MACRO, SCE_JULIA_SYMBOL, SCE_JULIA_STRINGINTERP}, Token::attribute);
        set({SCE_JULIA_LEXERROR}, Token::danger);
    } else if (lexer == "nim") {
        set(

            {SCE_NIM_COMMENT, SCE_NIM_COMMENTDOC, SCE_NIM_COMMENTLINE, SCE_NIM_COMMENTLINEDOC},
            Token::comment, false, true);
        set({SCE_NIM_WORD}, Token::keyword, true);
        set({SCE_NIM_NUMBER}, Token::number);
        set({SCE_NIM_STRING, SCE_NIM_CHARACTER, SCE_NIM_TRIPLE, SCE_NIM_TRIPLEDOUBLE,
             SCE_NIM_BACKTICKS},
            Token::string);
        set({SCE_NIM_FUNCNAME}, Token::type, true);
        set({SCE_NIM_STRINGEOL, SCE_NIM_NUMERROR}, Token::danger);
    } else if (lexer == "latex") {
        set({SCE_L_COMMENT, SCE_L_COMMENT2}, Token::comment, false, true);
        set({SCE_L_COMMAND, SCE_L_SHORTCMD}, Token::keyword, true);
        set({SCE_L_TAG, SCE_L_TAG2}, Token::type);
        set({SCE_L_MATH, SCE_L_MATH2}, Token::attribute);
        set({SCE_L_VERBATIM, SCE_L_CMDOPT}, Token::string);
        set({SCE_L_ERROR}, Token::danger);
    } else if (lexer == "asm") {
        set({SCE_ASM_COMMENT, SCE_ASM_COMMENTBLOCK, SCE_ASM_COMMENTDIRECTIVE}, Token::comment,
            false, true);
        set({SCE_ASM_CPUINSTRUCTION, SCE_ASM_MATHINSTRUCTION, SCE_ASM_EXTINSTRUCTION},
            Token::keyword, true);
        set({SCE_ASM_REGISTER}, Token::type);
        set({SCE_ASM_DIRECTIVE, SCE_ASM_DIRECTIVEOPERAND}, Token::attribute);
        set({SCE_ASM_NUMBER}, Token::number);
        set({SCE_ASM_STRING, SCE_ASM_CHARACTER, SCE_ASM_STRINGBACKQUOTE}, Token::string);
        set({SCE_ASM_STRINGEOL}, Token::danger);
    } else if (lexer == "coffeescript") {
        set({SCE_COFFEESCRIPT_COMMENT, SCE_COFFEESCRIPT_COMMENTLINE, SCE_COFFEESCRIPT_COMMENTDOC,
             SCE_COFFEESCRIPT_COMMENTBLOCK, SCE_COFFEESCRIPT_COMMENTLINEDOC},
            Token::comment, false, true);
        set({SCE_COFFEESCRIPT_WORD, SCE_COFFEESCRIPT_WORD2}, Token::keyword, true);
        set({SCE_COFFEESCRIPT_NUMBER}, Token::number);
        set({SCE_COFFEESCRIPT_STRING, SCE_COFFEESCRIPT_CHARACTER, SCE_COFFEESCRIPT_VERBATIM,
             SCE_COFFEESCRIPT_REGEX, SCE_COFFEESCRIPT_STRINGRAW},
            Token::string);
        set({SCE_COFFEESCRIPT_GLOBALCLASS, SCE_COFFEESCRIPT_INSTANCEPROPERTY}, Token::attribute);
        set({SCE_COFFEESCRIPT_STRINGEOL}, Token::danger);
    } else if (lexer == "verilog") {
        set({SCE_V_COMMENT, SCE_V_COMMENTLINE, SCE_V_COMMENTLINEBANG}, Token::comment, false, true);
        set({SCE_V_WORD}, Token::keyword, true);
        set({SCE_V_WORD2, SCE_V_WORD3, SCE_V_USER}, Token::type);
        set({SCE_V_NUMBER}, Token::number);
        set({SCE_V_STRING}, Token::string);
        set({SCE_V_PREPROCESSOR, SCE_V_INPUT, SCE_V_OUTPUT, SCE_V_INOUT}, Token::attribute);
        set({SCE_V_STRINGEOL}, Token::danger);
    } else if (lexer == "vhdl") {
        set({SCE_VHDL_COMMENT, SCE_VHDL_COMMENTLINEBANG, SCE_VHDL_BLOCK_COMMENT}, Token::comment,
            false, true);
        set({SCE_VHDL_KEYWORD}, Token::keyword, true);
        set({SCE_VHDL_STDOPERATOR, SCE_VHDL_STDFUNCTION, SCE_VHDL_STDPACKAGE, SCE_VHDL_STDTYPE,
             SCE_VHDL_USERWORD},
            Token::type);
        set({SCE_VHDL_ATTRIBUTE}, Token::attribute);
        set({SCE_VHDL_NUMBER}, Token::number);
        set({SCE_VHDL_STRING}, Token::string);
        set({SCE_VHDL_STRINGEOL}, Token::danger);
    } else if (lexer == "caml") {
        set({SCE_CAML_COMMENT, SCE_CAML_COMMENT1, SCE_CAML_COMMENT2, SCE_CAML_COMMENT3},
            Token::comment, false, true);
        set({SCE_CAML_KEYWORD}, Token::keyword, true);
        set({SCE_CAML_KEYWORD2, SCE_CAML_KEYWORD3, SCE_CAML_TAGNAME}, Token::type);
        set({SCE_CAML_NUMBER}, Token::number);
        set({SCE_CAML_STRING, SCE_CAML_CHAR}, Token::string);
        set({SCE_CAML_LINENUM}, Token::attribute);
    } else if (lexer == "fsharp") {
        set({SCE_FSHARP_COMMENT, SCE_FSHARP_COMMENTLINE}, Token::comment, false, true);
        set({SCE_FSHARP_KEYWORD}, Token::keyword, true);
        set(

            {SCE_FSHARP_KEYWORD2, SCE_FSHARP_KEYWORD3, SCE_FSHARP_KEYWORD4, SCE_FSHARP_KEYWORD5},
            Token::type);
        set({SCE_FSHARP_NUMBER}, Token::number);
        set({SCE_FSHARP_STRING, SCE_FSHARP_CHARACTER, SCE_FSHARP_VERBATIM, SCE_FSHARP_QUOTATION,
             SCE_FSHARP_FORMAT_SPEC},
            Token::string);
        set({SCE_FSHARP_PREPROCESSOR, SCE_FSHARP_ATTRIBUTE}, Token::attribute);
    } else if (lexer == "gdscript") {
        set({SCE_GD_COMMENTLINE, SCE_GD_COMMENTBLOCK}, Token::comment, false, true);
        set({SCE_GD_WORD, SCE_GD_WORD2}, Token::keyword, true);
        set({SCE_GD_NUMBER}, Token::number);
        set({SCE_GD_STRING, SCE_GD_CHARACTER, SCE_GD_TRIPLE, SCE_GD_TRIPLEDOUBLE}, Token::string);
        set({SCE_GD_CLASSNAME, SCE_GD_FUNCNAME}, Token::type, true);
        set({SCE_GD_ANNOTATION, SCE_GD_NODEPATH}, Token::attribute);
        set({SCE_GD_STRINGEOL}, Token::danger);
    }
    return table;
}

} // namespace

const TokenStyles& tokenStyles(const std::string_view lexerName) {
    static std::mutex mutex;
    static std::map<std::string, TokenStyles, std::less<>> tables;
    const std::lock_guard lock(mutex);
    auto found = tables.find(lexerName);
    if (found == tables.end()) {
        found = tables.emplace(std::string(lexerName), tableFor(lexerName)).first;
    }
    return found->second;
}

TokenStyle tokenStyle(const std::string_view lexerName, const int style) {
    if (style < 0 || style >= static_cast<int>(std::tuple_size_v<TokenStyles>)) {
        return {};
    }
    return tokenStyles(lexerName)[static_cast<std::size_t>(style)];
}

} // namespace ketplus::syntax
