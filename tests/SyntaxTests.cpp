#include "KetPlusSyntax.h"
#include "ketplus/syntax/Highlighter.h"
#include "ketplus/syntax/Lexers.h"
#include "ketplus/syntax/SyntaxDefinition.h"
#include "ketplus/syntax/Tokens.h"

#include <ILexer.h>
#include <SciLexer.h>

#include <chrono>
#include <cstring>
#include <iostream>
#include <string>
#include <string_view>

using namespace ketplus::syntax;

namespace {

int failures = 0;

void check(const bool condition, const std::string_view what, const int line) {
    if (!condition) {
        ++failures;
        std::cerr << "FAIL line " << line << ": " << what << '\n';
    }
}

#define CHECK(condition) check((condition), #condition, __LINE__)

std::string_view nameFor(const std::string_view path) { return definitionForPath(path).name; }

// The token covering `needle`'s first byte in `text`, and whether one run covers it all.
struct Found final {
    TokenStyle style;
    bool whole = false;
};

Found tokenOf(const std::string_view syntax, const std::string_view text,
              const std::string_view needle) {
    const std::size_t at = text.find(needle);
    for (const TokenRun& run : highlight(*definitionByName(syntax), text)) {
        if (run.start <= at && at < run.start + run.length) {
            return {run.style, at + needle.size() <= run.start + run.length};
        }
    }
    return {{}, true};
}

void pathsPickTheDesktopSyntax() {
    CHECK(nameFor("src/editor/EditorWidget.cpp") == "c-cpp");
    CHECK(nameFor("include/x.HPP") == "c-cpp");
    CHECK(nameFor("apps/web/index.tsx") == "javascript-typescript");
    CHECK(nameFor("CMakeLists.txt") == "cmake");
    CHECK(nameFor("cmake/Dependencies.cmake") == "cmake");
    CHECK(nameFor("a.b/Makefile") == "makefile");
    CHECK(nameFor("Dockerfile") == "dockerfile");
    CHECK(nameFor("Jenkinsfile") == "groovy");
    CHECK(nameFor("README") == "markdown");
    CHECK(nameFor("readme.rst") == "markdown");
    CHECK(nameFor("notes.txt") == "plain");
    CHECK(nameFor("LICENSE") == "plain");
    CHECK(nameFor(".env") == "properties");
    CHECK(nameFor(".editorconfig") == "properties");
    CHECK(nameFor("styles/app.scss") == "scss");
    CHECK(nameFor("Sources/App.swift") == "swift");
    CHECK(nameFor("Info.plist") == "xml");
    CHECK(nameFor("main.m") == "objective-c");
    CHECK(nameFor("x.patch") == "diff");
    CHECK(nameFor("script") == "generic");
    CHECK(nameFor("archive.") == "generic");
    CHECK(nameFor("") == "generic");
}

void everySyntaxHasItsLexer() {
    for (const SyntaxChoice& choice : choices()) {
        const SyntaxDefinition* definition = definitionByName(choice.name);
        CHECK(definition != nullptr);
        if (definition == nullptr) {
            continue;
        }
        Scintilla::ILexer5* lexer = createLexer(*definition);
        CHECK(lexer != nullptr);
        if (lexer == nullptr) {
            std::cerr << "  no lexer " << definition->lexer << " for " << choice.name << '\n';
        } else {
            lexer->Release();
        }
    }
    CHECK(createLexer("cobol") == nullptr);
}

void choicesAreSortedByDisplayName() {
    const auto& all = choices();
    CHECK(all.size() == 58);
    CHECK(std::string_view(all.front().displayName) == "Assembly");
    CHECK(displayName("c-cpp") == "C / C++");
    CHECK(displayName("large-file") == "Large File");
    CHECK(displayName("nope") == "nope");
}

void cppTokensMatchTheDesktopTheme() {
    const std::string_view text = "#include <x>\nint main() {\n  return 42; // done\n}\n";
    const Found keyword = tokenOf("c-cpp", text, "return");
    CHECK(keyword.style == (TokenStyle{Token::keyword, true, false}));
    CHECK(keyword.whole);
    CHECK(tokenOf("c-cpp", text, "42").style.token == Token::number);
    CHECK(tokenOf("c-cpp", text, "// done").style == (TokenStyle{Token::comment, false, true}));
    CHECK(tokenOf("c-cpp", text, "// done").whole);
    CHECK(tokenOf("c-cpp", text, "#include").style.token == Token::attribute);
    CHECK(tokenOf("c-cpp", text, "main").style.token == Token::function);
}

void typescriptSplitsDeclarationsFromControlKeywords() {
    const std::string_view text = "export const forms: Record<string, Form> = {};\n"
                                  "async function save(id: number) {\n"
                                  "  if (!id) return null;\n"
                                  "}\n";
    CHECK(tokenOf("javascript-typescript", text, "export").style ==
          (TokenStyle{Token::keyword, true, false}));
    CHECK(tokenOf("javascript-typescript", text, "return").style.token == Token::keyword);
    CHECK(tokenOf("javascript-typescript", text, "const").style ==
          (TokenStyle{Token::declaration, true, false}));
    CHECK(tokenOf("javascript-typescript", text, "async").style.token == Token::declaration);
    CHECK(tokenOf("javascript-typescript", text, "function").style.token == Token::declaration);
    CHECK(tokenOf("javascript-typescript", text, "Record").style.token == Token::type);
    CHECK(tokenOf("javascript-typescript", text, "string").style.token == Token::type);
    CHECK(tokenOf("javascript-typescript", text, "number").style.token == Token::type);
    CHECK(tokenOf("javascript-typescript", text, "forms").style.token == Token::plain);
    CHECK(tokenOf("javascript-typescript", text, "Form").style.token == Token::type);
    // C and C++ leave the fourth keyword set empty, so nothing there is a declaration.
    CHECK(tokenOf("c-cpp", "static int x;\n", "static").style.token == Token::keyword);
}

void identifiersTakeTheirRoleFromTheirNeighbours() {
    const std::string_view text =
        "export class BrowserService extends Base {\n"
        "  summarize(nodes) {\n"
        "    const size = Buffer.byteLength(JSON.stringify(nodes));\n"
        "    if (size > LIMITS.summaryMaxBytes) nodes.push(node?.text, ...rest);\n"
        "    return new Summary(size);\n"
        "  }\n"
        "}\n"
        "function load(id) { return cache->entries; }\n";
    const auto token = [&](const std::string_view word) {
        return tokenOf("javascript-typescript", text, word).style;
    };
    CHECK(token("BrowserService") == (TokenStyle{Token::type, false, false}));
    CHECK(token("Base").token == Token::type);
    CHECK(token("summarize") == (TokenStyle{Token::function, false, false}));
    CHECK(token("byteLength").token == Token::function);
    CHECK(token("stringify").token == Token::function);
    CHECK(token("push").token == Token::function);
    CHECK(token("load").token == Token::function);
    CHECK(token("Buffer").token == Token::type);
    CHECK(token("Summary").token == Token::type);
    CHECK(token("summaryMaxBytes") == (TokenStyle{Token::property, false, false}));
    CHECK(token("text").token == Token::property);
    CHECK(token("entries").token == Token::property);
    // A global class in the syntax's type list stays a type.
    CHECK(token("JSON").token == Token::type);
    CHECK(token("LIMITS") == (TokenStyle{Token::constant, false, false}));
    CHECK(token("nodes").token == Token::plain);
    CHECK(token("size").token == Token::plain);
    CHECK(token("rest").token == Token::plain);
    CHECK(token("id").token == Token::plain);
    // The pass leaves every other style alone.
    CHECK(token("class").token == Token::declaration);
    CHECK(token("return").token == Token::keyword);
    // Syntaxes without identifierRoles keep identifiers plain.
    CHECK(tokenOf("generic", "Foo.bar(BAZ);\n", "bar").style.token == Token::plain);
}

void identifierRolesFollowAnEditedLine() {
    // Scintilla restyles from a line start; a later range sees the same neighbours.
    const auto* definition = definitionByName("javascript-typescript");
    CHECK(definition != nullptr && definition->identifierRoles);
    const std::string text = "let a = 1;\nitems.map(MAX_SIZE);\n";
    const std::vector<unsigned char> styles = styleBytes(*definition, text);
    CHECK(styles[text.find("map")] == identifierStyle::function);
    CHECK(styles[text.find("MAX_SIZE")] == identifierStyle::constant);
    CHECK(styles[text.find("items")] == SCE_C_IDENTIFIER);
}

void jsonAndScssTokens() {
    const std::string_view json =
        "{\n  \"name\": \"ketplus\",\n  \"private\": true,\n  \"n\": 3\n}\n";
    CHECK(tokenOf("json", json, "\"name\"").style.token == Token::keyword);
    CHECK(tokenOf("json", json, "\"ketplus\"").style.token == Token::string);
    CHECK(tokenOf("json", json, "true").style == (TokenStyle{Token::keyword, true, false}));
    CHECK(tokenOf("json", json, "3").style.token == Token::number);

    const std::string_view scss = "$gap: 4px;\n.a { color: red; }\n";
    CHECK(tokenOf("scss", scss, "color").style.token == Token::secondary);
    CHECK(tokenOf("scss", scss, "a {").style.token == Token::keyword);
}

void sqlQuotesEndAndStayLinear() {
    const SyntaxDefinition& sql = *definitionByName("sql");
    // An Oracle q'...' quote ends at its delimiter's complement, also at the start of the text
    // and right after another one.
    const std::string_view text = "q'[it's]' q'#x#'as;";
    const std::vector<unsigned char> styles = styleBytes(sql, text);
    CHECK(styles.size() == text.size());
    if (styles.size() == text.size()) {
        CHECK(styles[0] == SCE_SQL_QOPERATOR && styles[8] == SCE_SQL_QOPERATOR);
        CHECK(styles[9] == SCE_SQL_DEFAULT);
        CHECK(styles[10] == SCE_SQL_QOPERATOR && styles[15] == SCE_SQL_QOPERATOR);
        CHECK(styles[16] == SCE_SQL_WORD);
    }

    // An unclosed one runs to the end without rescanning back to its opening on every character:
    // a dump that never closes one used to take minutes.
    std::string dump = "q'#";
    while (dump.size() < 2 * 1024 * 1024) {
        dump += "INSERT INTO t VALUES (1,'x\\'y'),(2,'z');\n";
    }
    const auto started = std::chrono::steady_clock::now();
    const std::vector<unsigned char> dumpStyles = styleBytes(sql, dump);
    const auto elapsed = std::chrono::steady_clock::now() - started;
    CHECK(dumpStyles.size() == dump.size() && dumpStyles.back() == SCE_SQL_QOPERATOR);
    CHECK(elapsed < std::chrono::seconds(5));
}

void runsKeepCharactersWhole() {
    const std::string text = "x = 1 # ünïcode ✓\r# next\rprint('é')\n\xff\xfe = 2\n";
    for (const TokenRun& run : highlight(*definitionByName("python"), text)) {
        CHECK(run.start < text.size() && run.start + run.length <= text.size());
        const auto first = static_cast<unsigned char>(text[run.start]);
        CHECK(!(first >= 0x80 && first < 0xC0));
        if (run.start + run.length < text.size()) {
            const auto after = static_cast<unsigned char>(text[run.start + run.length]);
            CHECK(!(after >= 0x80 && after < 0xC0));
        }
    }
    CHECK(tokenOf("python", text, "# ünïcode ✓").whole);
    // A lone CR ends the line, so the next line's code is not part of the comment.
    CHECK(tokenOf("python", text, "print").style.token == Token::plain);
    CHECK(tokenOf("python", text, "# next").whole);
    CHECK(tokenOf("python", text, "'é'").style.token == Token::string);
}

void emptyAndPlainTexts() {
    CHECK(highlight(*definitionByName("c-cpp"), "").empty());
    CHECK(highlight(*definitionByName("plain"), "int x = 1;").empty());
}

void cInterface() {
    const char* text = "fn main() { let x = \"s\"; }";
    KPSyntaxRun* runs = nullptr;
    std::size_t count = 0;
    CHECK(std::string_view(kp_syntax_name_for_path("src/main.rs")) == "rust");
    CHECK(kp_syntax_highlight("rust", text, std::strlen(text), &runs, &count) == 0);
    CHECK(count >= 3);
    bool sawKeyword = false;
    for (std::size_t index = 0; index < count; ++index) {
        if (runs[index].token == KPSyntaxTokenKeyword && runs[index].start == 0) {
            sawKeyword = runs[index].length == 2 && (runs[index].flags & KPSyntaxFlagBold) != 0;
        }
    }
    CHECK(sawKeyword);
    kp_syntax_runs_free(runs);

    CHECK(kp_syntax_highlight("cobol", text, std::strlen(text), &runs, &count) != 0);
    CHECK(runs == nullptr && count == 0);
    CHECK(kp_syntax_highlight("rust", "", 0, &runs, &count) == 0);
    CHECK(runs == nullptr && count == 0);
}

} // namespace

int main() {
    pathsPickTheDesktopSyntax();
    everySyntaxHasItsLexer();
    choicesAreSortedByDisplayName();
    cppTokensMatchTheDesktopTheme();
    typescriptSplitsDeclarationsFromControlKeywords();
    identifiersTakeTheirRoleFromTheirNeighbours();
    identifierRolesFollowAnEditedLine();
    jsonAndScssTokens();
    sqlQuotesEndAndStayLinear();
    runsKeepCharactersWhole();
    emptyAndPlainTexts();
    cInterface();
    if (failures > 0) {
        std::cerr << failures << " check(s) failed\n";
        return 1;
    }
    std::cout << "all syntax checks passed\n";
    return 0;
}
