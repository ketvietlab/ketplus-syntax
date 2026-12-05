// Locals queries: which nodes open a scope, which identifiers define a name and of what kind,
// and which refer to one. Written for KetPlus from the MIT `queries/locals.scm` of
// tree-sitter-javascript and tree-sitter-typescript, which mark definitions without a kind.
// Capture names: @scope, @definition.<kind> (parameter, variable, function, class, type,
// import) and @reference.
#include "LocalsQueries.h"

namespace ketplus::syntax {
namespace {

// Node types both grammars have.
constexpr std::string_view javascriptLocals = R"scm(
[
  (program)
  (statement_block)
  (function_declaration)
  (function_expression)
  (generator_function_declaration)
  (generator_function)
  (arrow_function)
  (method_definition)
  (class_declaration)
  (class)
  (for_statement)
  (for_in_statement)
  (catch_clause)
] @scope

(function_declaration name: (identifier) @definition.function)
(generator_function_declaration name: (identifier) @definition.function)
(variable_declarator name: (identifier) @definition.variable)
(variable_declarator name: (object_pattern (shorthand_property_identifier_pattern) @definition.variable))
(variable_declarator name: (object_pattern (pair_pattern value: (identifier) @definition.variable)))
(variable_declarator name: (array_pattern (identifier) @definition.variable))
(catch_clause parameter: (identifier) @definition.variable)
(for_in_statement left: (identifier) @definition.variable)
(arrow_function parameter: (identifier) @definition.parameter)

(import_clause (identifier) @definition.import)
(namespace_import (identifier) @definition.import)
(import_specifier name: (identifier) @definition.import !alias)
(import_specifier alias: (identifier) @definition.import)

(identifier) @reference
(shorthand_property_identifier) @reference
)scm";

constexpr std::string_view javascriptOnlyLocals = R"scm(
(class_declaration name: (identifier) @definition.class)
(formal_parameters (identifier) @definition.parameter)
(formal_parameters (assignment_pattern left: (identifier) @definition.parameter))
(formal_parameters (rest_pattern (identifier) @definition.parameter))
(formal_parameters (object_pattern (shorthand_property_identifier_pattern) @definition.parameter))
(formal_parameters (object_pattern (object_assignment_pattern left: (shorthand_property_identifier_pattern) @definition.parameter)))
(formal_parameters (array_pattern (identifier) @definition.parameter))
)scm";

constexpr std::string_view typescriptOnlyLocals = R"scm(
[
  (abstract_class_declaration)
  (function_signature)
] @scope

(class_declaration name: (type_identifier) @definition.class)
(abstract_class_declaration name: (type_identifier) @definition.class)
(interface_declaration name: (type_identifier) @definition.type)
(type_alias_declaration name: (type_identifier) @definition.type)
(enum_declaration name: (identifier) @definition.type)
(function_signature name: (identifier) @definition.function)

(required_parameter pattern: (identifier) @definition.parameter)
(optional_parameter pattern: (identifier) @definition.parameter)
(required_parameter pattern: (rest_pattern (identifier) @definition.parameter))
(required_parameter pattern: (object_pattern (shorthand_property_identifier_pattern) @definition.parameter))
(required_parameter pattern: (object_pattern (object_assignment_pattern left: (shorthand_property_identifier_pattern) @definition.parameter)))
(required_parameter pattern: (array_pattern (identifier) @definition.parameter))

(type_identifier) @reference
)scm";

} // namespace

std::string localsQuery(const std::string_view grammar) {
    std::string query(javascriptLocals);
    if (grammar == "javascript") {
        query += javascriptOnlyLocals;
    } else {
        query += typescriptOnlyLocals;
    }
    return query;
}

} // namespace ketplus::syntax
