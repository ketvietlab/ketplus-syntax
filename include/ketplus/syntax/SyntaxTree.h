#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ketplus::syntax {

// The tree-sitter grammar for a file name, by its extension: "typescript", "tsx" or "javascript".
// Empty when no grammar is built in for it.
[[nodiscard]] std::string_view treeGrammarForPath(std::string_view path);

// What a name defined in the file is.
enum class LocalKind : std::uint8_t {
    parameter,
    variable,
    function,
    classType, // a class, which is both a value and a type
    type,      // an interface, type alias or enum
    import,    // a name an import statement binds; its meaning is in the imported module
};

// Byte offsets into the text given to SyntaxTree::update().
struct ByteRange final {
    std::size_t begin = 0;
    std::size_t end = 0;

    [[nodiscard]] bool empty() const noexcept { return end <= begin; }
    friend bool operator==(const ByteRange& left, const ByteRange& right) {
        return left.begin == right.begin && left.end == right.end;
    }
};

// Where a name under the cursor is defined in the same file, and what is written there.
struct LocalDefinition final {
    ByteRange name; // the defining identifier
    LocalKind kind = LocalKind::variable;
    ByteRange signature; // the declaration up to its body: `function f(a: T): R`, `const x: T = 1`
    ByteRange comment;   // the comments right above it (for a parameter, above its function)
    ByteRange type;      // the type annotation of a variable or parameter, with its `:`
    bool atDefinition = false; // the offset is on the defining identifier itself
};

// An identifier and the kind of the local definition it resolves to.
struct LocalReference final {
    ByteRange range;
    LocalKind kind = LocalKind::variable;
};

// A name another file can import from this one, as written here.
struct ModuleExport final {
    std::string name; // as exported: `default` for the default export
    LocalKind kind = LocalKind::variable;
    std::string signature; // the declaration up to its body, at most a few dozen lines
    std::string comment;   // the comments right above it, with their delimiters
};

// A name this file exports from another module: `export { a as b } from "./m"` is name `b`,
// importedName `a`; `export * from "./m"` has an empty name and importedName `*`, and
// `export * as ns from "./m"` name `ns`. A name the file imports and then exports is one too.
struct ModuleReexport final {
    std::string name;
    std::string importedName;
    std::string specifier;
};

// A name an import statement binds: importedName is `default` for a default import and `*`
// for a namespace import.
struct ModuleImport final {
    std::string localName;
    std::string importedName;
    std::string specifier;
};

// What other files can see of a module, read from its top-level statements.
struct ModuleSummary final {
    std::vector<ModuleExport> exports;
    std::vector<ModuleReexport> reexports;
    std::vector<ModuleImport> imports;
};

// One parsed buffer. update() reparses incrementally from the previous tree, so callers may call
// it whenever the text may have changed; unchanged text costs one comparison. Answers come from
// the last tree that finished within the limits. Not thread-safe: one owner calls it.
class SyntaxTree final {
  public:
    struct Limits final {
        std::size_t maxBytes = 4 * 1024 * 1024;   // larger texts are not parsed
        std::uint64_t parseBudgetMicros = 250000; // a parse that runs longer is abandoned
    };

    // Null for a grammar this library does not have.
    [[nodiscard]] static std::unique_ptr<SyntaxTree> create(std::string_view grammar,
                                                            Limits limits);
    [[nodiscard]] static std::unique_ptr<SyntaxTree> create(std::string_view grammar) {
        return create(grammar, Limits{});
    }
    ~SyntaxTree();
    SyntaxTree(const SyntaxTree&) = delete;
    SyntaxTree& operator=(const SyntaxTree&) = delete;

    // Parses `text`. False when it is over the size limit or the parse ran over budget; the tree
    // is then dropped, and queries answer nothing until a parse succeeds.
    bool update(std::string_view text);
    // Drops the tree, so the next update() parses from scratch: for reusing one SyntaxTree on
    // unrelated texts.
    void clear();
    [[nodiscard]] bool ready() const noexcept;
    [[nodiscard]] std::string_view grammar() const noexcept;
    [[nodiscard]] std::string_view text() const noexcept;
    // Increases with each tree that differs from the one before.
    [[nodiscard]] std::uint64_t version() const noexcept;
    // Duration of the last parse, in microseconds.
    [[nodiscard]] std::uint64_t lastParseMicros() const noexcept;
    // What the last update() changed, in the new text: everything between the common prefix and
    // the common suffix of the old and new text. Empty for a first parse or no change.
    [[nodiscard]] ByteRange lastChange() const noexcept;

    // The local definition the identifier at `offset` resolves to, in the scopes around it.
    // Nothing for a property name, a keyword, or a name the file does not define.
    [[nodiscard]] std::optional<LocalDefinition> definitionAt(std::size_t offset) const;
    // Identifiers in `range` that resolve to a parameter or a variable of a function scope, for
    // colouring; references to module-level names and imports are left out.
    [[nodiscard]] std::vector<LocalReference> localReferences(ByteRange range) const;
    // When `change` touches a parameter list, the whole function it belongs to, whose uses of
    // the parameters may now resolve differently; empty otherwise.
    [[nodiscard]] ByteRange functionOfParameters(ByteRange change) const;

    // The exports, re-exports and imports of the module.
    [[nodiscard]] ModuleSummary moduleSummary() const;
    // The import that the name at `offset` comes from: an imported binding, or a member of a
    // namespace import (`ns.member`, `ns.Type`), as importedName `member` from its module.
    [[nodiscard]] std::optional<ModuleImport> importAt(std::size_t offset) const;

  private:
    struct Impl;
    explicit SyntaxTree(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

// The summary of a module text in `grammar`, parsed from scratch. Nothing when the grammar is
// unknown or the text is over the limits. Reuses a parser per thread.
[[nodiscard]] std::optional<ModuleSummary>
summarizeModule(std::string_view grammar, std::string_view text, SyntaxTree::Limits limits);

} // namespace ketplus::syntax
