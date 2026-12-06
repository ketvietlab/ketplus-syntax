#include "ketplus/syntax/Highlighter.h"
#include "ketplus/syntax/Lexers.h"
#include "ketplus/syntax/SyntaxDefinition.h"
#include "ketplus/syntax/SyntaxTree.h"

#include "Document.h"

#include <ILexer.h>

#include <chrono>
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

std::string_view slice(const SyntaxTree& tree, const ByteRange range) {
    return tree.text().substr(range.begin, range.end - range.begin);
}

// The definition the `occurrence`-th match of `needle` resolves to (0-based), hovered in its
// middle.
std::optional<LocalDefinition> at(const SyntaxTree& tree, const std::string_view needle,
                                  const int occurrence = 0) {
    std::size_t from = 0;
    std::size_t found = std::string_view::npos;
    for (int i = 0; i <= occurrence; ++i) {
        found = tree.text().find(needle, from);
        if (found == std::string_view::npos)
            return std::nullopt;
        from = found + 1;
    }
    return tree.definitionAt(found + needle.size() / 2);
}

constexpr std::string_view typescript = R"ts(import { readFile } from "node:fs";
import * as path from "node:path";

const LIMIT = 3;

/**
 * Greets someone by name.
 * @param name Who to greet.
 */
export function greet(name: string, times = LIMIT): string {
    const message: string = `Hello, ${name}`;
    let count = 0;
    for (const line of [message]) {
        count += times;
    }
    return message.repeat(count);
}

// Not attached: a blank line follows.

interface Person {
    name: string;
}

/** A person who can be greeted. */
class Greeter {
    constructor(private readonly person: Person) {}
    greet(prefix?: string) {
        return prefix + greet(this.person.name);
    }
}

const shout = (text: string): string => text.toUpperCase();
type Loud = ReturnType<typeof shout>;
try {
    readFile(path.join("a", "b"), () => {});
} catch (error) {
    console.log(error, Greeter, LIMIT);
}
)ts";

void grammarsComeFromTheExtension() {
    CHECK(treeGrammarForPath("src/app.ts") == "typescript");
    CHECK(treeGrammarForPath("src/App.TSX") == "tsx");
    CHECK(treeGrammarForPath("lib/index.mjs") == "javascript");
    CHECK(treeGrammarForPath("lib/types.d.cts") == "typescript");
    CHECK(treeGrammarForPath("a.jsx") == "javascript");
    CHECK(treeGrammarForPath("main.cpp").empty());
    CHECK(treeGrammarForPath(".ts").empty());
    CHECK(SyntaxTree::create("cobol") == nullptr);
    for (const char* grammar : {"typescript", "tsx", "javascript"})
        CHECK(SyntaxTree::create(grammar) != nullptr);
}

void functionsShowTheirSignatureAndDocComment() {
    const auto tree = SyntaxTree::create("typescript");
    CHECK(tree->update(typescript));
    CHECK(tree->ready());
    // A call inside the class resolves to the module-level function.
    const auto call = at(*tree, "greet(this");
    CHECK(call.has_value());
    if (!call)
        return;
    CHECK(call->kind == LocalKind::function);
    CHECK(!call->atDefinition);
    CHECK(slice(*tree, call->signature) == "function greet(name: string, times = LIMIT): string");
    CHECK(slice(*tree, call->comment) ==
          "/**\n * Greets someone by name.\n * @param name Who to greet.\n */");
    const auto self = at(*tree, "greet(name");
    CHECK(self && self->atDefinition && self->kind == LocalKind::function);
}

void parametersAndLocalsResolveInTheirScope() {
    const auto tree = SyntaxTree::create("typescript");
    tree->update(typescript);
    const auto parameter = at(*tree, "name}");
    CHECK(parameter && parameter->kind == LocalKind::parameter);
    if (parameter) {
        CHECK(slice(*tree, parameter->signature) == "name: string");
        CHECK(slice(*tree, parameter->type) == ": string");
        // A parameter shows its function's doc comment, which describes it.
        CHECK(slice(*tree, parameter->comment).find("@param name") != std::string_view::npos);
    }
    const auto optional = at(*tree, "prefix +");
    CHECK(optional && optional->kind == LocalKind::parameter &&
          slice(*tree, optional->signature) == "prefix?: string");
    const auto defaulted = at(*tree, "times;");
    CHECK(defaulted && slice(*tree, defaulted->signature) == "times = LIMIT");

    const auto local = at(*tree, "message.repeat");
    CHECK(local && local->kind == LocalKind::variable);
    if (local) {
        CHECK(slice(*tree, local->signature) == "const message: string = `Hello, ${name}`");
        CHECK(slice(*tree, local->type) == ": string");
        CHECK(local->comment.empty());
    }
    const auto loop = at(*tree, "line of");
    CHECK(loop && loop->atDefinition &&
          slice(*tree, loop->signature) == "for (const line of [message])");
    const auto caught = at(*tree, "error,");
    CHECK(caught && slice(*tree, caught->signature) == "catch (error)");
    const auto constant = at(*tree, "LIMIT);");
    CHECK(constant && slice(*tree, constant->signature) == "const LIMIT = 3");
}

void typesClassesAndArrowsShowTheirHead() {
    const auto tree = SyntaxTree::create("typescript");
    tree->update(typescript);
    const auto interface = at(*tree, "Person)");
    CHECK(interface && interface->kind == LocalKind::type);
    CHECK(interface &&
          slice(*tree, interface->signature) == "interface Person {\n    name: string;\n}");
    CHECK(interface && interface->comment.empty()); // a blank line separates the comment
    const auto type = at(*tree, "Loud");
    CHECK(type && slice(*tree, type->signature) == "type Loud = ReturnType<typeof shout>;");
    const auto klass = at(*tree, "Greeter, LIMIT");
    CHECK(klass && klass->kind == LocalKind::classType);
    CHECK(klass && slice(*tree, klass->signature) == "class Greeter");
    CHECK(klass && slice(*tree, klass->comment) == "/** A person who can be greeted. */");
    const auto arrow = at(*tree, "shout>");
    CHECK(arrow && arrow->kind == LocalKind::variable);
    CHECK(arrow && slice(*tree, arrow->signature) == "const shout = (text: string): string");
}

void importsPropertiesAndUnknownNamesAreNotLocal() {
    const auto tree = SyntaxTree::create("typescript");
    tree->update(typescript);
    const auto imported = at(*tree, "readFile(path");
    CHECK(imported && imported->kind == LocalKind::import);
    CHECK(imported && slice(*tree, imported->signature) == "import { readFile } from \"node:fs\";");
    const auto namespaceImport = at(*tree, "path.join");
    CHECK(namespaceImport && namespaceImport->kind == LocalKind::import);
    CHECK(!at(*tree, "join"));          // a property
    CHECK(!at(*tree, "console"));       // a global the file does not define
    CHECK(!at(*tree, "toUpperCase"));   // a method
    CHECK(!tree->definitionAt(1));      // `import`, a keyword
    CHECK(!tree->definitionAt(100000)); // past the end
}

void editsAreFollowedIncrementally() {
    const auto tree = SyntaxTree::create("typescript");
    std::string text = "function f(a: number) {\n    return a;\n}\n";
    tree->update(text);
    const auto first = tree->version();
    CHECK(tree->update(text));
    CHECK(tree->version() == first); // unchanged text keeps the tree
    text.replace(text.find("a: number"), 1, "count");
    text.replace(text.rfind("a;"), 1, "count");
    CHECK(tree->update(text));
    CHECK(tree->version() > first);
    CHECK(tree->lastChange().begin == text.find("count"));
    const auto renamed = at(*tree, "count;");
    CHECK(renamed && renamed->kind == LocalKind::parameter &&
          slice(*tree, renamed->signature) == "count: number");
    CHECK(!tree->functionOfParameters(tree->lastChange()).empty());
    // An unsaved, half-typed buffer still answers what it can.
    text += "const broken = (";
    CHECK(tree->update(text));
    CHECK(at(*tree, "count;").has_value());
}

void javascriptAndTsxHaveTheirOwnPatterns() {
    const auto js = SyntaxTree::create("javascript");
    js->update("/** Adds. */\nfunction add(a, b = 1, ...rest) {\n  return a + b + rest.length;\n}\n"
               "class Box {}\nnew Box(add(1));\n");
    const auto a = at(*js, "a +");
    CHECK(a && a->kind == LocalKind::parameter && slice(*js, a->signature) == "a");
    CHECK(a && slice(*js, a->comment) == "/** Adds. */");
    const auto rest = at(*js, "rest.");
    CHECK(rest && rest->kind == LocalKind::parameter);
    const auto box = at(*js, "Box(");
    CHECK(box && box->kind == LocalKind::classType && slice(*js, box->signature) == "class Box");

    const auto tsx = SyntaxTree::create("tsx");
    tsx->update("function View({ title }: { title: string }) {\n  return <h1>{title}</h1>;\n}\n");
    const auto title = at(*tsx, "title}<");
    CHECK(title && title->kind == LocalKind::parameter);
}

void localReferencesFindParametersForColouring() {
    const auto tree = SyntaxTree::create("typescript");
    const std::string text =
        "const top = 1;\nfunction f(a: number) {\n  const b = a + top;\n  return b;\n}\n";
    tree->update(text);
    const auto references = tree->localReferences({0, text.size()});
    std::string parameters;
    std::string variables;
    for (const auto& reference : references) {
        auto& into = reference.kind == LocalKind::parameter ? parameters : variables;
        into += std::string(slice(*tree, reference.range)) + " ";
    }
    CHECK(parameters == "a a ");
    CHECK(variables == "b b "); // `top` is module-level, not a function's local
    // A range sees only what is in it.
    const auto inner = tree->localReferences({text.find("a +"), text.find("a +") + 1});
    CHECK(inner.size() == 1 && inner.front().kind == LocalKind::parameter);
}

void theLexerStylesParameters() {
    const auto* definition = definitionByName("javascript-typescript");
    CHECK(definition != nullptr);
    if (definition == nullptr)
        return;
    const std::string_view text = "function f(name: string, other) {\n  return name + other;\n}";
    const auto styles = styleBytes(*definition, text, "typescript");
    const auto plain = styleBytes(*definition, text);
    const auto use = text.find("name +");
    CHECK(styles[use] == identifierStyle::parameter);
    CHECK(styles[text.find("name:")] == identifierStyle::parameter);
    CHECK(styles[text.find("other)")] == identifierStyle::parameter);
    CHECK(plain[use] != identifierStyle::parameter);
    // Function names keep the identifier pass's style.
    CHECK(styles[text.find('f')] == plain[text.find('f')]);
    bool parameterToken = false;
    for (const TokenRun& run : highlight(*definition, text, "typescript"))
        parameterToken = parameterToken || run.style.token == Token::parameter;
    CHECK(parameterToken);
    // The lexer's tree answers hover.
    Scintilla::ILexer5* lexer = createLexer(*definition, "typescript");
    CHECK(syntaxTreeOf(lexer) != nullptr);
    lexer->Release();
    lexer = createLexer(*definition);
    CHECK(syntaxTreeOf(lexer) == nullptr);
    lexer->Release();
}

void theLexerEndsStyledAtItsRange() {
    const auto* definition = definitionByName("javascript-typescript");
    CHECK(definition != nullptr);
    if (definition == nullptr)
        return;
    // The last parameter sits well before the end, as in a long minified line.
    const std::string text = "function f(name) { return name; }" + std::string(200, ' ') + "1;";
    Document document(text);
    Scintilla::ILexer5* lexer = createLexer(*definition, "typescript");
    lexer->Lex(0, static_cast<Sci_Position>(text.size()), 0, &document);
    lexer->Release();
    CHECK(document.styles()[text.find("name;")] == identifierStyle::parameter);
    // Scintilla lexes from its styled end again on the next paint.
    CHECK(document.endStyled() == static_cast<Sci_Position>(text.size()));
}

void limitsAreKept() {
    SyntaxTree::Limits limits;
    limits.maxBytes = 64;
    const auto tree = SyntaxTree::create("typescript", limits);
    CHECK(tree->update("const a = 1;"));
    CHECK(!tree->update(std::string(65, ' ')));
    CHECK(!tree->ready());
    CHECK(!tree->definitionAt(0));

    limits.maxBytes = 64 * 1024 * 1024;
    limits.parseBudgetMicros = 1;
    const auto slow = SyntaxTree::create("typescript", limits);
    std::string big;
    while (big.size() < 4 * 1024 * 1024)
        big += "function f(a: number) { return a * 2 + g(a, [1, 2, 3]); }\n";
    CHECK(!slow->update(big)); // over budget: dropped, not half-parsed
    CHECK(!slow->ready());
}

// Prints parse and lookup times for a large file; numbers for docs, not pass/fail.
const ModuleExport* exportNamed(const ModuleSummary& summary, const std::string_view name) {
    for (const auto& item : summary.exports) {
        if (item.name == name)
            return &item;
    }
    return nullptr;
}

const ModuleReexport* reexportNamed(const ModuleSummary& summary, const std::string_view name) {
    for (const auto& item : summary.reexports) {
        if (item.name == name)
            return &item;
    }
    return nullptr;
}

void modulesSummarizeTheirExports() {
    constexpr std::string_view module = R"ts(import { helper as help } from "./helper";
import Base, * as util from "../util";
import type { Shape } from "@app/shapes";
import legacy = require("legacy");

/** Adds two numbers. */
export function add(a: number, b = 1): number {
    return a + b;
}

// The table.
export const table: Record<string, number> = { one: 1 }, other = 2;
export interface Point { x: number; y: number }
export type Id = string;
export enum Color { red, green }
export abstract class Widget extends Base {}
/** Declared elsewhere. */
export declare function declared(x: string): void;
/** Ambient too. */
declare const ambient: number;
const local = 3;
function inner(): void {}
export { local as renamed, inner, help as helper2 };
export default class Main {}
export * from "./all";
export * as everything from "./namespace";
export { a as b, default as c } from "./other";
)ts";
    const auto summary = summarizeModule("typescript", module, SyntaxTree::Limits{});
    CHECK(summary.has_value());
    if (!summary)
        return;
    const auto* add = exportNamed(*summary, "add");
    CHECK(add && add->kind == LocalKind::function);
    CHECK(add && add->signature == "function add(a: number, b = 1): number");
    CHECK(add && add->comment == "/** Adds two numbers. */");
    const auto* table = exportNamed(*summary, "table");
    CHECK(table && table->kind == LocalKind::variable);
    CHECK(table && table->signature == "table: Record<string, number> = { one: 1 }");
    CHECK(table && table->comment == "// The table.");
    CHECK(exportNamed(*summary, "other") != nullptr);
    CHECK(exportNamed(*summary, "Point") &&
          exportNamed(*summary, "Point")->kind == LocalKind::type);
    CHECK(exportNamed(*summary, "Id") &&
          exportNamed(*summary, "Id")->signature == "type Id = string;");
    CHECK(exportNamed(*summary, "Color") != nullptr);
    CHECK(exportNamed(*summary, "Widget") &&
          exportNamed(*summary, "Widget")->kind == LocalKind::classType);
    const auto* declared = exportNamed(*summary, "declared");
    CHECK(declared && declared->kind == LocalKind::function);
    CHECK(declared && declared->comment == "/** Declared elsewhere. */");
    CHECK(exportNamed(*summary, "renamed") &&
          exportNamed(*summary, "renamed")->signature == "const local = 3");
    CHECK(exportNamed(*summary, "inner") != nullptr);
    CHECK(exportNamed(*summary, "local") == nullptr);
    CHECK(exportNamed(*summary, "default") &&
          exportNamed(*summary, "default")->signature == "class Main");
    const auto* helper = reexportNamed(*summary, "helper2");
    CHECK(helper && helper->importedName == "helper" && helper->specifier == "./helper");
    const auto* all = reexportNamed(*summary, "");
    CHECK(all && all->importedName == "*" && all->specifier == "./all");
    const auto* everything = reexportNamed(*summary, "everything");
    CHECK(everything && everything->importedName == "*" && everything->specifier == "./namespace");
    CHECK(reexportNamed(*summary, "b") && reexportNamed(*summary, "b")->importedName == "a");
    CHECK(reexportNamed(*summary, "c") && reexportNamed(*summary, "c")->importedName == "default");

    CHECK(summary->imports.size() == 5);
    const auto imported = [&](std::string_view local) -> const ModuleImport* {
        for (const auto& item : summary->imports) {
            if (item.localName == local)
                return &item;
        }
        return nullptr;
    };
    CHECK(imported("help") && imported("help")->importedName == "helper");
    CHECK(imported("Base") && imported("Base")->importedName == "default");
    CHECK(imported("util") && imported("util")->importedName == "*" &&
          imported("util")->specifier == "../util");
    CHECK(imported("Shape") && imported("Shape")->specifier == "@app/shapes");
    CHECK(imported("legacy") && imported("legacy")->importedName == "*");
}

void largeValuesAreLeftOut() {
    std::string fields;
    for (int i = 0; i < 400; ++i)
        fields += "    field" + std::to_string(i) + ": 'int?',\n";
    const std::string module =
        "export const models = {\n" + fields + "};\nexport default {\n" + fields + "};\n";
    const auto summary = summarizeModule("typescript", module, SyntaxTree::Limits{});
    CHECK(summary.has_value());
    if (!summary)
        return;
    const auto* models = exportNamed(*summary, "models");
    CHECK(models && models->signature == "const models = …");
    const auto* fallback = exportNamed(*summary, "default");
    CHECK(fallback && fallback->signature.size() < 100);
    CHECK(!summarizeModule("python", "x = 1", SyntaxTree::Limits{}));
}

void importsAreFoundUnderTheCursor() {
    auto tree = SyntaxTree::create("typescript");
    constexpr std::string_view text = R"ts(import { readFile as read } from "node:fs";
import * as path from "node:path";
import type * as shapes from "./shapes";
read(path.join("a", "b"));
let s: shapes.Circle;
const local = 1;
local;
)ts";
    CHECK(tree->update(text));
    const auto offsetOf = [&](std::string_view needle, int occurrence = 0) {
        std::size_t found = text.find(needle);
        for (int i = 0; i < occurrence; ++i)
            found = text.find(needle, found + 1);
        return found + 1;
    };
    auto imported = tree->importAt(offsetOf("read(", 0));
    CHECK(imported && imported->importedName == "readFile" && imported->specifier == "node:fs");
    imported = tree->importAt(offsetOf("join"));
    CHECK(imported && imported->importedName == "join" && imported->specifier == "node:path");
    imported = tree->importAt(offsetOf("Circle"));
    CHECK(imported && imported->importedName == "Circle" && imported->specifier == "./shapes");
    imported = tree->importAt(offsetOf("path.join"));
    CHECK(imported && imported->importedName == "*");
    CHECK(!tree->importAt(offsetOf("local;")));
}

void measure() {
    std::string big;
    int functions = 0;
    while (big.size() < 1024 * 1024) {
        big += "/** Doc " + std::to_string(functions) + ". */\nexport function f" +
               std::to_string(functions) +
               "(a: number, b: string): string {\n  const c = a + b.length;\n  return "
               "b.repeat(c);\n}\n";
        ++functions;
    }
    big += "console.log(f0(1, \"x\"));\n"; // a module-level name, used far from its definition
    const auto tree = SyntaxTree::create("typescript");
    tree->update(big);
    const auto firstParse = tree->lastParseMicros();
    big.insert(big.size() / 2, " ");
    tree->update(big);
    const auto reparse = tree->lastParseMicros();
    const auto started = std::chrono::steady_clock::now();
    (void)tree->definitionAt(big.rfind("c);"));
    const auto firstLookup = std::chrono::duration_cast<std::chrono::microseconds>(
                                 std::chrono::steady_clock::now() - started)
                                 .count();
    const auto again = std::chrono::steady_clock::now();
    for (int i = 0; i < 100; ++i)
        (void)tree->definitionAt(big.rfind("c);"));
    const auto lookup = std::chrono::duration_cast<std::chrono::microseconds>(
                            std::chrono::steady_clock::now() - again)
                            .count() /
                        100;
    const auto moduleStarted = std::chrono::steady_clock::now();
    const auto moduleName = tree->definitionAt(big.rfind("f0(") + 1);
    const auto moduleLookup = std::chrono::duration_cast<std::chrono::microseconds>(
                                  std::chrono::steady_clock::now() - moduleStarted)
                                  .count();
    CHECK(moduleName && moduleName->kind == LocalKind::function);
    const auto colouring = std::chrono::steady_clock::now();
    const auto middle = big.size() / 2;
    const auto references = tree->localReferences({middle, middle + 4000});
    const auto colourMicros = std::chrono::duration_cast<std::chrono::microseconds>(
                                  std::chrono::steady_clock::now() - colouring)
                                  .count();
    std::cout << "measure: colouring 4 KB in the middle " << colourMicros << " us ("
              << references.size() << " locals)\n";
    std::cout << "measure: 1 MiB, " << functions << " functions: parse " << firstParse
              << " us, one-byte reparse " << reparse << " us, first lookup " << firstLookup
              << " us, later lookups " << lookup << " us, first module-level lookup "
              << moduleLookup << " us\n";
}

} // namespace

int main(int argc, char** argv) {
    grammarsComeFromTheExtension();
    functionsShowTheirSignatureAndDocComment();
    parametersAndLocalsResolveInTheirScope();
    typesClassesAndArrowsShowTheirHead();
    importsPropertiesAndUnknownNamesAreNotLocal();
    editsAreFollowedIncrementally();
    javascriptAndTsxHaveTheirOwnPatterns();
    localReferencesFindParametersForColouring();
    theLexerStylesParameters();
    theLexerEndsStyledAtItsRange();
    limitsAreKept();
    modulesSummarizeTheirExports();
    largeValuesAreLeftOut();
    importsAreFoundUnderTheCursor();
    if (argc > 1 && std::string_view(argv[1]) == "--measure")
        measure();
    if (failures > 0) {
        std::cerr << failures << " check(s) failed\n";
        return 1;
    }
    std::cout << "ketplus_syntax_tree_tests passed\n";
    return 0;
}
