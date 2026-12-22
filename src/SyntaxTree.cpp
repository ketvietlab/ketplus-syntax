#include "ketplus/syntax/SyntaxTree.h"

#include "LocalsQueries.h"

#include <tree_sitter/api.h>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <string>
#include <unordered_map>

extern "C" {
const TSLanguage* tree_sitter_javascript();
const TSLanguage* tree_sitter_typescript();
const TSLanguage* tree_sitter_tsx();
}

namespace ketplus::syntax {
namespace {

// Declarations longer than this show only their head (up to the body), not the whole text.
constexpr std::size_t wholeDeclarationBytes = 1500;
// A signature kept in a module summary stops after this many bytes, at a line end.
constexpr std::size_t summarySignatureBytes = 2000;

std::string_view extensionOf(const std::string_view path) {
    const auto slash = path.find_last_of("/\\");
    const auto name = slash == std::string_view::npos ? path : path.substr(slash + 1);
    const auto dot = name.rfind('.');
    return dot == std::string_view::npos || dot == 0 ? std::string_view{} : name.substr(dot + 1);
}

bool equalsIgnoringCase(const std::string_view left, const std::string_view right) {
    return left.size() == right.size() &&
           std::equal(left.begin(), left.end(), right.begin(), [](char a, char b) {
               const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; };
               return lower(a) == lower(b);
           });
}

const TSLanguage* languageFor(const std::string_view grammar) {
    if (grammar == "typescript")
        return tree_sitter_typescript();
    if (grammar == "tsx")
        return tree_sitter_tsx();
    if (grammar == "javascript")
        return tree_sitter_javascript();
    return nullptr;
}

TSPoint pointAt(const std::string_view text, const std::size_t offset) {
    TSPoint point{0, 0};
    std::size_t lineStart = 0;
    for (std::size_t i = 0; i < offset && i < text.size(); ++i) {
        if (text[i] == '\n') {
            ++point.row;
            lineStart = i + 1;
        }
    }
    point.column = static_cast<std::uint32_t>(offset - lineStart);
    return point;
}

bool is(const TSNode node, const char* type) {
    return !ts_node_is_null(node) && std::strcmp(ts_node_type(node), type) == 0;
}

bool isAnyOf(const TSNode node, std::initializer_list<const char*> types) {
    return std::any_of(types.begin(), types.end(),
                       [&](const char* type) { return is(node, type); });
}

ByteRange rangeOf(const TSNode node) {
    if (ts_node_is_null(node))
        return {};
    return {ts_node_start_byte(node), ts_node_end_byte(node)};
}

TSNode field(const TSNode node, const char* name) {
    return ts_node_child_by_field_name(node, name, static_cast<std::uint32_t>(std::strlen(name)));
}

TSNode ancestor(TSNode node, std::initializer_list<const char*> types) {
    for (node = ts_node_parent(node); !ts_node_is_null(node); node = ts_node_parent(node)) {
        if (isAnyOf(node, types))
            return node;
    }
    return node;
}

struct Scope final {
    TSNode node;
    std::unordered_map<std::string_view, std::vector<std::size_t>> names; // definitions by name
};

struct Definition final {
    TSNode node;
    LocalKind kind;
    std::size_t scope;
};

struct Locals final {
    std::vector<Scope> scopes;
    std::unordered_map<const void*, std::size_t> scopeOfNode;
    std::vector<Definition> definitions;
    std::unordered_map<std::uint32_t, std::size_t> definitionAtStart; // by name start byte
    std::vector<TSNode> references;
};

} // namespace

std::string_view treeGrammarForPath(const std::string_view path) {
    const auto extension = extensionOf(path);
    for (const char* ts : {"ts", "mts", "cts"}) {
        if (equalsIgnoringCase(extension, ts))
            return "typescript";
    }
    if (equalsIgnoringCase(extension, "tsx"))
        return "tsx";
    for (const char* js : {"js", "jsx", "mjs", "cjs"}) {
        if (equalsIgnoringCase(extension, js))
            return "javascript";
    }
    return {};
}

struct SyntaxTree::Impl final {
    std::string grammar;
    Limits limits;
    TSParser* parser = nullptr;
    TSQuery* query = nullptr;
    TSTree* tree = nullptr;
    std::string text;
    std::uint64_t version = 0;
    std::uint64_t parseMicros = 0;
    ByteRange change;
    std::vector<int> captureKinds; // per capture id: -1 scope, -2 reference, else a LocalKind

    mutable std::uint64_t windowVersion = 0;
    mutable ByteRange windowRange;
    mutable Locals window; // the top-level statements colouring last asked about
    mutable std::uint64_t hoverVersion = 0;
    mutable ByteRange hoverRange;
    mutable Locals hoverWindow; // the top-level statement hover last asked about

    ~Impl() {
        if (tree)
            ts_tree_delete(tree);
        if (query)
            ts_query_delete(query);
        if (parser)
            ts_parser_delete(parser);
    }

    std::string_view textOf(const TSNode node) const {
        const auto range = rangeOf(node);
        return std::string_view(text).substr(range.begin, range.end - range.begin);
    }

    // The scope a node is in: its nearest ancestor that opens one.
    static std::optional<std::size_t> scopeAbove(const Locals& locals, TSNode node) {
        for (node = ts_node_parent(node); !ts_node_is_null(node); node = ts_node_parent(node)) {
            const auto found = locals.scopeOfNode.find(node.id);
            if (found != locals.scopeOfNode.end())
                return found->second;
        }
        return std::nullopt;
    }

    // Locals of the top-level statements that `range` touches: enough to resolve names to
    // parameters and function locals there, far cheaper than the whole file.
    const Locals& indexAround(const ByteRange range) const {
        return indexAround(range, windowVersion, windowRange, window);
    }

    const Locals& indexAround(const ByteRange range, std::uint64_t& cachedVersion,
                              ByteRange& cachedRange, Locals& cached) const {
        ByteRange statements = range;
        if (tree) {
            // A cursor steps between siblings in constant time; ts_node_child(i) does not.
            TSTreeCursor cursor = ts_tree_cursor_new(ts_tree_root_node(tree));
            if (ts_tree_cursor_goto_first_child_for_byte(
                    &cursor, static_cast<std::uint32_t>(range.begin)) >= 0) {
                do {
                    const TSNode child = ts_tree_cursor_current_node(&cursor);
                    if (ts_node_start_byte(child) >= range.end)
                        break;
                    if (ts_node_end_byte(child) > range.begin) {
                        statements.begin =
                            std::min<std::size_t>(statements.begin, ts_node_start_byte(child));
                        statements.end =
                            std::max<std::size_t>(statements.end, ts_node_end_byte(child));
                    }
                } while (ts_tree_cursor_goto_next_sibling(&cursor));
            }
            ts_tree_cursor_delete(&cursor);
        }
        if (cachedVersion != version || !(cachedRange == statements)) {
            cachedVersion = version;
            cachedRange = statements;
            build(cached, statements);
        }
        return cached;
    }

    // The module-level definition of `name`: the first top-level statement that defines it.
    // Only statements whose text contains the name are indexed, so a lookup costs about as much
    // as those statements rather than the whole file.
    std::optional<Definition> moduleDefinition(const std::string_view name) const {
        if (!tree || name.empty())
            return std::nullopt;
        std::optional<Definition> found;
        TSTreeCursor cursor = ts_tree_cursor_new(ts_tree_root_node(tree));
        if (ts_tree_cursor_goto_first_child(&cursor)) {
            Locals statement;
            do {
                const ByteRange range = rangeOf(ts_tree_cursor_current_node(&cursor));
                if (std::string_view(text)
                        .substr(range.begin, range.end - range.begin)
                        .find(name) == std::string_view::npos)
                    continue;
                build(statement, range);
                for (const Scope& scope : statement.scopes) {
                    if (!is(scope.node, "program"))
                        continue;
                    const auto names = scope.names.find(name);
                    if (names != scope.names.end() && !names->second.empty())
                        found = statement.definitions[names->second.front()];
                    break;
                }
            } while (!found && ts_tree_cursor_goto_next_sibling(&cursor));
        }
        ts_tree_cursor_delete(&cursor);
        return found;
    }

    void build(Locals& locals, const ByteRange range) const {
        locals = {};
        if (!tree)
            return;
        TSQueryCursor* cursor = ts_query_cursor_new();
        ts_query_cursor_set_byte_range(cursor, static_cast<std::uint32_t>(range.begin),
                                       static_cast<std::uint32_t>(range.end));
        ts_query_cursor_exec(cursor, query, ts_tree_root_node(tree));
        TSQueryMatch match;
        std::uint32_t captureIndex = 0;
        std::vector<std::pair<TSNode, LocalKind>> found;
        while (ts_query_cursor_next_capture(cursor, &match, &captureIndex)) {
            const TSQueryCapture& capture = match.captures[captureIndex];
            const int kind = captureKinds[capture.index];
            if (kind == -1) {
                if (locals.scopeOfNode.count(capture.node.id) == 0) {
                    locals.scopeOfNode.emplace(capture.node.id, locals.scopes.size());
                    locals.scopes.push_back({capture.node, {}});
                }
            } else if (kind == -2) {
                locals.references.push_back(capture.node);
            } else {
                found.emplace_back(capture.node, static_cast<LocalKind>(kind));
            }
        }
        ts_query_cursor_delete(cursor);

        for (const auto& [node, kind] : found) {
            const auto start = ts_node_start_byte(node);
            if (locals.definitionAtStart.count(start) != 0)
                continue; // the first, most specific pattern wins
            auto scope = scopeAbove(locals, node);
            if (!scope)
                continue;
            // A function, class or type name belongs to the scope around its declaration,
            // which may itself open a scope.
            const bool hoisted = kind == LocalKind::function || kind == LocalKind::classType ||
                                 kind == LocalKind::type;
            if (hoisted && ts_node_eq(locals.scopes[*scope].node, ts_node_parent(node))) {
                const auto outer = scopeAbove(locals, locals.scopes[*scope].node);
                if (outer)
                    scope = outer;
            }
            const std::size_t index = locals.definitions.size();
            locals.definitions.push_back({node, kind, *scope});
            locals.definitionAtStart.emplace(start, index);
            locals.scopes[*scope].names[textOf(node)].push_back(index);
        }
    }

    std::optional<std::size_t> resolve(const Locals& index, const TSNode reference) const {
        const auto own = index.definitionAtStart.find(ts_node_start_byte(reference));
        if (own != index.definitionAtStart.end() &&
            ts_node_eq(index.definitions[own->second].node, reference))
            return own->second;
        const auto name = textOf(reference);
        for (TSNode node = ts_node_parent(reference); !ts_node_is_null(node);
             node = ts_node_parent(node)) {
            const auto scope = index.scopeOfNode.find(node.id);
            if (scope == index.scopeOfNode.end())
                continue;
            const auto& names = index.scopes[scope->second].names;
            const auto definitions = names.find(name);
            if (definitions != names.end() && !definitions->second.empty())
                return definitions->second.front();
        }
        return std::nullopt;
    }

    // From `node` to the start of its body, without the space before it.
    ByteRange head(const TSNode node) const {
        auto range = rangeOf(node);
        const TSNode body = field(node, "body");
        if (!ts_node_is_null(body))
            range.end = ts_node_start_byte(body);
        while (range.end > range.begin &&
               (text[range.end - 1] == ' ' || text[range.end - 1] == '\t' ||
                text[range.end - 1] == '\n' || text[range.end - 1] == '\r'))
            --range.end;
        if (!range.empty() && is(node, "arrow_function") && range.end >= 2 &&
            text.compare(range.end - 2, 2, "=>") == 0) {
            range.end -= 2; // `(a) =>`: show the parameters and return type only
            while (range.end > range.begin && text[range.end - 1] == ' ')
                --range.end;
        }
        return range;
    }

    // The comments right above `node`, or above the `declare` or export statement it is in.
    ByteRange commentAbove(TSNode node) const {
        if (is(ts_node_parent(node), "ambient_declaration"))
            node = ts_node_parent(node);
        if (is(ts_node_parent(node), "export_statement"))
            node = ts_node_parent(node);
        ByteRange range;
        TSPoint top = ts_node_start_point(node);
        for (TSNode previous = ts_node_prev_sibling(node); is(previous, "comment");
             previous = ts_node_prev_sibling(previous)) {
            if (ts_node_end_point(previous).row + 1 < top.row)
                break; // a blank line separates it
            if (range.empty())
                range.end = ts_node_end_byte(previous);
            range.begin = ts_node_start_byte(previous);
            top = ts_node_start_point(previous);
        }
        return range;
    }

    // The statement a function value is declared by: `const f = () => {}` for its arrow.
    TSNode declarationOfFunction(const TSNode function) const {
        const TSNode parent = ts_node_parent(function);
        if (is(parent, "variable_declarator")) {
            const TSNode declaration = ts_node_parent(parent);
            if (isAnyOf(declaration, {"lexical_declaration", "variable_declaration"}))
                return declaration;
        }
        return function;
    }

    LocalDefinition describe(const Definition& definition) const {
        LocalDefinition result;
        result.name = rangeOf(definition.node);
        result.kind = definition.kind;
        const TSNode node = definition.node;
        switch (definition.kind) {
        case LocalKind::parameter: {
            TSNode parameter = node;
            for (TSNode up = ts_node_parent(node); !ts_node_is_null(up); up = ts_node_parent(up)) {
                if (is(up, "formal_parameters") || is(up, "arrow_function"))
                    break;
                parameter = up;
            }
            result.signature = rangeOf(parameter);
            result.type = rangeOf(field(parameter, "type"));
            const TSNode function =
                ancestor(node, {"function_declaration", "function_expression",
                                "generator_function_declaration", "generator_function",
                                "arrow_function", "method_definition", "function_signature"});
            if (!ts_node_is_null(function))
                result.comment = commentAbove(declarationOfFunction(function));
            break;
        }
        case LocalKind::variable: {
            const TSNode declarator = ancestor(node, {"variable_declarator"});
            if (!ts_node_is_null(declarator)) {
                const TSNode declaration = ts_node_parent(declarator);
                const TSNode value = field(declarator, "value");
                result.type = rangeOf(field(declarator, "type"));
                const bool single = ts_node_named_child_count(declaration) == 1;
                result.signature = rangeOf(single ? declaration : declarator);
                if (isAnyOf(value, {"arrow_function", "function_expression", "generator_function"}))
                    result.signature.end = head(value).end;
                else if (single && !ts_node_is_null(value))
                    result.signature.end = ts_node_end_byte(declarator);
                result.comment = commentAbove(declaration);
            } else {
                // `catch (e)`, `for (const x of xs)`: the statement up to its body.
                TSNode owner = ts_node_parent(node);
                while (!ts_node_is_null(owner) && ts_node_is_null(field(owner, "body")))
                    owner = ts_node_parent(owner);
                result.signature = ts_node_is_null(owner) ? rangeOf(node) : head(owner);
            }
            break;
        }
        case LocalKind::function:
        case LocalKind::classType:
        case LocalKind::type: {
            const TSNode declaration = ts_node_parent(node);
            const auto whole = rangeOf(declaration);
            const bool showWhole = is(declaration, "type_alias_declaration") ||
                                   is(declaration, "function_signature") ||
                                   (definition.kind == LocalKind::type &&
                                    whole.end - whole.begin <= wholeDeclarationBytes);
            result.signature = showWhole ? whole : head(declaration);
            result.comment = commentAbove(declaration);
            break;
        }
        case LocalKind::import: {
            const TSNode statement = ancestor(node, {"import_statement"});
            result.signature = rangeOf(statement);
            break;
        }
        }
        return result;
    }

    // ---- Module summaries ----

    std::string slice(const ByteRange range) const {
        if (range.empty() || range.end > text.size())
            return {};
        return text.substr(range.begin, range.end - range.begin);
    }

    // The text of a name node: an identifier, or a string literal without its quotes.
    std::string nameText(const TSNode node) const {
        std::string_view value = textOf(node);
        if (is(node, "string") && value.size() >= 2)
            value = value.substr(1, value.size() - 2);
        return std::string(value);
    }

    static std::string bounded(std::string signature) {
        if (signature.size() <= summarySignatureBytes)
            return signature;
        const auto cut = signature.rfind('\n', summarySignatureBytes);
        signature.resize(cut == std::string::npos ? summarySignatureBytes : cut);
        signature += "\n…";
        return signature;
    }

    ModuleExport exportOf(const TSNode name, const LocalKind kind, std::string exportedName) const {
        const LocalDefinition definition = describe({name, kind, 0});
        ModuleExport result;
        result.name = std::move(exportedName);
        result.kind = kind;
        ByteRange signature = definition.signature;
        // `export const table = { ...thousands of lines }`: the declaration without its value.
        if (kind == LocalKind::variable &&
            signature.end - signature.begin > wholeDeclarationBytes) {
            const TSNode value = field(ancestor(name, {"variable_declarator"}), "value");
            if (!ts_node_is_null(value) && ts_node_start_byte(value) > signature.begin) {
                signature.end = ts_node_start_byte(value);
                result.signature = slice(signature) + "…";
            }
        }
        if (result.signature.empty())
            result.signature = slice(signature);
        result.signature = bounded(std::move(result.signature));
        result.comment = slice(definition.comment);
        return result;
    }

    static std::optional<LocalKind> declarationKind(const TSNode node) {
        if (isAnyOf(node, {"function_declaration", "generator_function_declaration",
                           "function_signature"}))
            return LocalKind::function;
        if (isAnyOf(node, {"class_declaration", "abstract_class_declaration"}))
            return LocalKind::classType;
        if (isAnyOf(node, {"interface_declaration", "type_alias_declaration", "enum_declaration",
                           "internal_module", "module"}))
            return LocalKind::type;
        return std::nullopt;
    }

    // The names a declaration after `export` (or `export default`) defines.
    void exportsOfDeclaration(const TSNode declaration, const char* defaultName,
                              std::vector<ModuleExport>& out) const {
        if (is(declaration, "ambient_declaration")) {
            for (std::uint32_t i = 0; i < ts_node_named_child_count(declaration); ++i)
                exportsOfDeclaration(ts_node_named_child(declaration, i), defaultName, out);
            return;
        }
        if (isAnyOf(declaration, {"lexical_declaration", "variable_declaration"})) {
            for (std::uint32_t i = 0; i < ts_node_named_child_count(declaration); ++i) {
                const TSNode name = field(ts_node_named_child(declaration, i), "name");
                if (is(name, "identifier"))
                    out.push_back(exportOf(name, LocalKind::variable, std::string(textOf(name))));
            }
            return;
        }
        const auto kind = declarationKind(declaration);
        if (!kind)
            return;
        const TSNode name = field(declaration, "name");
        if (isAnyOf(name, {"identifier", "type_identifier"})) {
            out.push_back(
                exportOf(name, *kind, defaultName ? defaultName : std::string(textOf(name))));
            return;
        }
        if (defaultName != nullptr) { // `export default function () {}`
            ModuleExport anonymous;
            anonymous.name = defaultName;
            anonymous.kind = *kind;
            anonymous.signature = bounded(slice(head(declaration)));
            anonymous.comment = slice(commentAbove(declaration));
            out.push_back(std::move(anonymous));
        }
    }

    // The imports one import statement makes.
    void importsOf(const TSNode statement, std::vector<ModuleImport>& out) const {
        std::string specifier = nameText(field(statement, "source"));
        for (std::uint32_t i = 0; i < ts_node_named_child_count(statement); ++i) {
            const TSNode child = ts_node_named_child(statement, i);
            if (is(child, "import_require_clause")) { // `import x = require("m")`
                const TSNode name = ts_node_named_child(child, 0);
                out.push_back({nameText(name), "*", nameText(field(child, "source"))});
                continue;
            }
            if (!is(child, "import_clause"))
                continue;
            for (std::uint32_t j = 0; j < ts_node_named_child_count(child); ++j) {
                const TSNode part = ts_node_named_child(child, j);
                if (is(part, "identifier")) {
                    out.push_back({nameText(part), "default", specifier});
                } else if (is(part, "namespace_import") && ts_node_named_child_count(part) > 0) {
                    out.push_back({nameText(ts_node_named_child(part, 0)), "*", specifier});
                } else if (is(part, "named_imports")) {
                    for (std::uint32_t k = 0; k < ts_node_named_child_count(part); ++k) {
                        const TSNode item = ts_node_named_child(part, k);
                        if (!is(item, "import_specifier"))
                            continue;
                        const TSNode name = field(item, "name");
                        const TSNode alias = field(item, "alias");
                        out.push_back({nameText(ts_node_is_null(alias) ? name : alias),
                                       nameText(name), specifier});
                    }
                }
            }
        }
    }

    template <typename Visit> void forEachTopLevel(Visit visit) const {
        if (!tree)
            return;
        TSTreeCursor cursor = ts_tree_cursor_new(ts_tree_root_node(tree));
        if (ts_tree_cursor_goto_first_child(&cursor)) {
            do {
                if (!visit(ts_tree_cursor_current_node(&cursor)))
                    break;
            } while (ts_tree_cursor_goto_next_sibling(&cursor));
        }
        ts_tree_cursor_delete(&cursor);
    }

    std::optional<ModuleImport> importOf(const std::string_view localName) const {
        std::optional<ModuleImport> found;
        forEachTopLevel([&](const TSNode node) {
            if (!is(node, "import_statement") ||
                textOf(node).find(localName) == std::string_view::npos)
                return true;
            std::vector<ModuleImport> imports;
            importsOf(node, imports);
            for (auto& item : imports) {
                if (item.localName == localName) {
                    found = std::move(item);
                    return false;
                }
            }
            return true;
        });
        return found;
    }

    // `export { a as b }` or `export default a`: what the local `a` is.
    void exportLocal(const std::string& localName, std::string exportedName,
                     ModuleSummary& summary) const {
        const auto definition = moduleDefinition(localName);
        if (!definition)
            return;
        if (definition->kind == LocalKind::import) {
            if (auto imported = importOf(localName))
                summary.reexports.push_back(
                    {std::move(exportedName), imported->importedName, imported->specifier});
            return;
        }
        summary.exports.push_back(
            exportOf(definition->node, definition->kind, std::move(exportedName)));
    }

    void exportsOf(const TSNode statement, ModuleSummary& summary) const {
        bool isDefault = false;
        for (std::uint32_t i = 0; i < ts_node_child_count(statement); ++i) {
            if (is(ts_node_child(statement, i), "default"))
                isDefault = true;
        }
        const TSNode source = field(statement, "source");
        const std::string specifier = ts_node_is_null(source) ? std::string() : nameText(source);
        const TSNode declaration = field(statement, "declaration");
        if (!ts_node_is_null(declaration)) {
            exportsOfDeclaration(declaration, isDefault ? "default" : nullptr, summary.exports);
            return;
        }
        const TSNode value = field(statement, "value");
        if (isDefault && !ts_node_is_null(value)) {
            if (is(value, "identifier")) {
                exportLocal(std::string(textOf(value)), "default", summary);
                return;
            }
            ModuleExport result;
            result.name = "default";
            result.kind = isAnyOf(value, {"arrow_function", "function_expression", "function",
                                          "generator_function"})
                              ? LocalKind::function
                          : is(value, "class") ? LocalKind::classType
                                               : LocalKind::variable;
            ByteRange signature = rangeOf(statement);
            if (result.kind != LocalKind::variable)
                signature.end = head(value).end;
            else if (signature.end - signature.begin > wholeDeclarationBytes)
                signature.end = ts_node_start_byte(value);
            result.signature = bounded(slice(signature));
            result.comment = slice(commentAbove(statement));
            summary.exports.push_back(std::move(result));
            return;
        }
        bool listed = false;
        for (std::uint32_t i = 0; i < ts_node_named_child_count(statement); ++i) {
            const TSNode child = ts_node_named_child(statement, i);
            if (is(child, "namespace_export") && ts_node_named_child_count(child) > 0) {
                summary.reexports.push_back(
                    {nameText(ts_node_named_child(child, 0)), "*", specifier});
                listed = true;
            } else if (is(child, "export_clause")) {
                listed = true;
                for (std::uint32_t k = 0; k < ts_node_named_child_count(child); ++k) {
                    const TSNode item = ts_node_named_child(child, k);
                    if (!is(item, "export_specifier"))
                        continue;
                    const TSNode name = field(item, "name");
                    const TSNode alias = field(item, "alias");
                    std::string exported = nameText(ts_node_is_null(alias) ? name : alias);
                    if (specifier.empty())
                        exportLocal(nameText(name), std::move(exported), summary);
                    else
                        summary.reexports.push_back(
                            {std::move(exported), nameText(name), specifier});
                }
            }
        }
        if (!listed && !specifier.empty()) // `export * from "./m"`
            summary.reexports.push_back({std::string(), "*", specifier});
    }
};

SyntaxTree::SyntaxTree(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
SyntaxTree::~SyntaxTree() = default;

std::unique_ptr<SyntaxTree> SyntaxTree::create(const std::string_view grammar, Limits limits) {
    const TSLanguage* language = languageFor(grammar);
    if (language == nullptr)
        return nullptr;
    auto impl = std::make_unique<Impl>();
    impl->grammar = std::string(grammar);
    impl->limits = limits;
    impl->parser = ts_parser_new();
    if (!ts_parser_set_language(impl->parser, language))
        return nullptr;
    const std::string source = localsQuery(grammar);
    std::uint32_t errorOffset = 0;
    TSQueryError error = TSQueryErrorNone;
    impl->query = ts_query_new(language, source.data(), static_cast<std::uint32_t>(source.size()),
                               &errorOffset, &error);
    if (impl->query == nullptr)
        return nullptr;
    const auto captures = ts_query_capture_count(impl->query);
    impl->captureKinds.resize(captures, -2);
    for (std::uint32_t id = 0; id < captures; ++id) {
        std::uint32_t length = 0;
        // Two statements: the call sets `length`, and argument evaluation order is unspecified.
        const char* const nameData = ts_query_capture_name_for_id(impl->query, id, &length);
        const std::string_view name(nameData, length);
        int kind = -2;
        if (name == "scope")
            kind = -1;
        else if (name == "definition.parameter")
            kind = int(LocalKind::parameter);
        else if (name == "definition.variable")
            kind = int(LocalKind::variable);
        else if (name == "definition.function")
            kind = int(LocalKind::function);
        else if (name == "definition.class")
            kind = int(LocalKind::classType);
        else if (name == "definition.type")
            kind = int(LocalKind::type);
        else if (name == "definition.import")
            kind = int(LocalKind::import);
        impl->captureKinds[id] = kind;
    }
    return std::unique_ptr<SyntaxTree>(new SyntaxTree(std::move(impl)));
}

bool SyntaxTree::update(const std::string_view text) {
    Impl& d = *impl_;
    if (d.tree && text == d.text)
        return true;
    if (text.size() > d.limits.maxBytes) {
        if (d.tree) {
            ts_tree_delete(d.tree);
            d.tree = nullptr;
            ++d.version;
        }
        d.text.clear();
        return false;
    }
    if (d.tree) {
        // One edit spanning everything between the common prefix and the common suffix.
        const std::string_view old = d.text;
        std::size_t prefix = 0;
        const std::size_t shorter = std::min(old.size(), text.size());
        while (prefix < shorter && old[prefix] == text[prefix])
            ++prefix;
        std::size_t suffix = 0;
        while (suffix < shorter - prefix &&
               old[old.size() - 1 - suffix] == text[text.size() - 1 - suffix])
            ++suffix;
        TSInputEdit edit;
        edit.start_byte = static_cast<std::uint32_t>(prefix);
        edit.old_end_byte = static_cast<std::uint32_t>(old.size() - suffix);
        edit.new_end_byte = static_cast<std::uint32_t>(text.size() - suffix);
        edit.start_point = pointAt(old, prefix);
        edit.old_end_point = pointAt(old, edit.old_end_byte);
        edit.new_end_point = pointAt(text, edit.new_end_byte);
        ts_tree_edit(d.tree, &edit);
        d.change = {prefix, edit.new_end_byte};
    } else {
        d.change = {};
    }

    struct Budget final {
        std::chrono::steady_clock::time_point deadline;
    } budget{std::chrono::steady_clock::now() +
             std::chrono::microseconds(d.limits.parseBudgetMicros)};
    TSParseOptions options{};
    options.payload = &budget;
    options.progress_callback = [](TSParseState* state) {
        return std::chrono::steady_clock::now() > static_cast<Budget*>(state->payload)->deadline;
    };
    struct Source final {
        std::string_view text;
    } source{text};
    TSInput input{};
    input.payload = &source;
    input.encoding = TSInputEncodingUTF8;
    input.read = [](void* payload, std::uint32_t byte, TSPoint, std::uint32_t* read) {
        const auto& view = static_cast<Source*>(payload)->text;
        if (byte >= view.size()) {
            *read = 0;
            return "";
        }
        *read = static_cast<std::uint32_t>(view.size() - byte);
        return view.data() + byte;
    };
    const auto started = std::chrono::steady_clock::now();
    TSTree* parsed = ts_parser_parse_with_options(d.parser, d.tree, input, options);
    d.parseMicros =
        static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(
                                       std::chrono::steady_clock::now() - started)
                                       .count());
    if (d.tree)
        ts_tree_delete(d.tree);
    d.tree = parsed;
    ++d.version;
    if (parsed == nullptr) {
        ts_parser_reset(d.parser);
        d.text.clear();
        return false;
    }
    d.text.assign(text);
    return true;
}

void SyntaxTree::clear() {
    Impl& d = *impl_;
    if (d.tree) {
        ts_tree_delete(d.tree);
        d.tree = nullptr;
        ++d.version;
    }
    d.text.clear();
    d.change = {};
}

bool SyntaxTree::ready() const noexcept { return impl_->tree != nullptr; }
std::string_view SyntaxTree::grammar() const noexcept { return impl_->grammar; }
std::string_view SyntaxTree::text() const noexcept { return impl_->text; }
std::uint64_t SyntaxTree::version() const noexcept { return impl_->version; }
std::uint64_t SyntaxTree::lastParseMicros() const noexcept { return impl_->parseMicros; }
ByteRange SyntaxTree::lastChange() const noexcept { return impl_->change; }

ByteRange SyntaxTree::functionOfParameters(const ByteRange change) const {
    const Impl& d = *impl_;
    if (!d.tree)
        return {};
    const auto begin = static_cast<std::uint32_t>(std::min(change.begin, d.text.size()));
    const auto end =
        static_cast<std::uint32_t>(std::min(std::max(change.end, change.begin + 1), d.text.size()));
    TSNode node = ts_node_descendant_for_byte_range(ts_tree_root_node(d.tree), begin, end);
    for (; !ts_node_is_null(node); node = ts_node_parent(node)) {
        const TSNode parameters = field(node, "parameters");
        const TSNode parameter = field(node, "parameter");
        if (ts_node_is_null(parameters) && ts_node_is_null(parameter))
            continue;
        const auto list = rangeOf(ts_node_is_null(parameters) ? parameter : parameters);
        if (list.begin <= end && begin <= list.end)
            return rangeOf(node);
    }
    return {};
}

std::optional<LocalDefinition> SyntaxTree::definitionAt(const std::size_t offset) const {
    const Impl& d = *impl_;
    if (!d.tree || offset > d.text.size())
        return std::nullopt;
    const TSNode root = ts_tree_root_node(d.tree);
    // The identifier the offset is in, or that ends right before it.
    for (const std::size_t at : {offset, offset > 0 ? offset - 1 : offset}) {
        const auto start = static_cast<std::uint32_t>(at);
        const TSNode node = ts_node_named_descendant_for_byte_range(root, start, start + 1);
        if (!isAnyOf(node, {"identifier", "type_identifier", "shorthand_property_identifier",
                            "shorthand_property_identifier_pattern"}) ||
            ts_node_end_byte(node) <= start)
            continue;
        const auto answer = [&](const Definition& definition) {
            auto result = d.describe(definition);
            result.atDefinition = ts_node_eq(definition.node, node);
            return result;
        };
        // The top-level statement around the name holds every scope between the name and the
        // module: a parameter or a local resolves there.
        const Locals& window =
            d.indexAround({at, at + 1}, d.hoverVersion, d.hoverRange, d.hoverWindow);
        const auto inWindow = d.resolve(window, node);
        if (inWindow && !is(window.scopes[window.definitions[*inWindow].scope].node, "program"))
            return answer(window.definitions[*inWindow]);
        // A module-level name may be defined in any other statement.
        if (const auto module = d.moduleDefinition(d.textOf(node)))
            return answer(*module);
        if (inWindow)
            return answer(window.definitions[*inWindow]);
        return std::nullopt;
    }
    return std::nullopt;
}

std::vector<LocalReference> SyntaxTree::localReferences(const ByteRange range) const {
    const Impl& d = *impl_;
    std::vector<LocalReference> result;
    if (!d.tree)
        return result;
    const auto& index = d.indexAround(range);
    const auto inRange = [&](const TSNode node) {
        return ts_node_start_byte(node) < range.end && ts_node_end_byte(node) > range.begin;
    };
    const auto local = [&](const Definition& definition) {
        if (definition.kind == LocalKind::parameter)
            return true;
        return definition.kind == LocalKind::variable &&
               !is(index.scopes[definition.scope].node, "program");
    };
    for (const auto& definition : index.definitions) {
        if (inRange(definition.node) && local(definition))
            result.push_back({rangeOf(definition.node), definition.kind});
    }
    // References are in document order: skip to the first one that can be in range.
    auto first = std::lower_bound(
        index.references.begin(), index.references.end(), range.begin,
        [](const TSNode node, const std::size_t begin) { return ts_node_end_byte(node) <= begin; });
    for (auto it = first; it != index.references.end(); ++it) {
        const TSNode reference = *it;
        if (ts_node_start_byte(reference) >= range.end)
            break;
        if (!inRange(reference) || index.definitionAtStart.count(ts_node_start_byte(reference)))
            continue;
        const auto resolved = d.resolve(index, reference);
        if (resolved && local(index.definitions[*resolved]))
            result.push_back({rangeOf(reference), index.definitions[*resolved].kind});
    }
    std::sort(result.begin(), result.end(), [](const LocalReference& a, const LocalReference& b) {
        return a.range.begin < b.range.begin;
    });
    return result;
}

ModuleSummary SyntaxTree::moduleSummary() const {
    const Impl& d = *impl_;
    ModuleSummary summary;
    d.forEachTopLevel([&](const TSNode node) {
        if (is(node, "import_statement"))
            d.importsOf(node, summary.imports);
        else if (is(node, "export_statement"))
            d.exportsOf(node, summary);
        return true;
    });
    return summary;
}

std::optional<ModuleImport> SyntaxTree::importAt(const std::size_t offset) const {
    const Impl& d = *impl_;
    if (!d.tree || offset > d.text.size())
        return std::nullopt;
    const TSNode root = ts_tree_root_node(d.tree);
    for (const std::size_t at : {offset, offset > 0 ? offset - 1 : offset}) {
        const auto start = static_cast<std::uint32_t>(at);
        const TSNode node = ts_node_named_descendant_for_byte_range(root, start, start + 1);
        if (ts_node_is_null(node) || ts_node_end_byte(node) <= start)
            continue;
        // `ns.member` and `ns.Type`, where `ns` is a namespace import.
        const TSNode parent = ts_node_parent(node);
        TSNode object{};
        if (is(node, "property_identifier") && is(parent, "member_expression") &&
            ts_node_eq(field(parent, "property"), node))
            object = field(parent, "object");
        else if (is(node, "type_identifier") && is(parent, "nested_type_identifier") &&
                 ts_node_eq(field(parent, "name"), node))
            object = field(parent, "module");
        if (is(object, "identifier")) {
            const auto definition = definitionAt(ts_node_start_byte(object));
            if (!definition || definition->kind != LocalKind::import)
                return std::nullopt;
            auto namespaceImport = d.importOf(d.slice(definition->name));
            if (!namespaceImport || namespaceImport->importedName != "*")
                return std::nullopt;
            const std::string member(d.textOf(node));
            return ModuleImport{member, member, namespaceImport->specifier};
        }
        if (!isAnyOf(node, {"identifier", "type_identifier", "shorthand_property_identifier"}))
            continue;
        const auto definition = definitionAt(at);
        if (!definition || definition->kind != LocalKind::import)
            return std::nullopt;
        return d.importOf(d.slice(definition->name));
    }
    return std::nullopt;
}

std::optional<ModuleSummary> summarizeModule(const std::string_view grammar,
                                             const std::string_view text,
                                             const SyntaxTree::Limits limits) {
    thread_local std::unordered_map<std::string, std::unique_ptr<SyntaxTree>> trees;
    auto& tree = trees[std::string(grammar)];
    if (!tree) {
        tree = SyntaxTree::create(grammar, limits);
        if (!tree)
            return std::nullopt;
    }
    tree->clear();
    // Limits are fixed at creation; one cached tree per grammar serves every call.
    if (!tree->update(text))
        return std::nullopt;
    return tree->moduleSummary();
}

} // namespace ketplus::syntax
