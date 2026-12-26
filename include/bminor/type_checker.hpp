#pragma once

#include "bminor/semantic_diagnostic.hpp"
#include "bminor/type.hpp"

#include <unordered_map>

namespace bminor {

struct TypeCheckResult {
    // Computed type of every visited expression and initializer list.
    std::unordered_map<const Node*, TypePtr> expression_types;
    // Keyed by the declaration node (VarDecl, FuncDecl, Param) of each accepted
    // Declaration. For functions this is that declaration's own signature.
    std::unordered_map<const Node*, TypePtr> declaration_types;
    // Indexed by SymbolId; the first accepted declaration, like Symbol::type.
    std::vector<TypePtr> symbol_types;
    std::vector<SemanticDiagnostic> diagnostics;

    bool has_errors() const;
    TypePtr type_of(const Node& expression) const;  // Null if never checked.
    // Type of a symbol as declared at a position; use it at call sites.
    TypePtr type_at(const SymbolTable& table, SymbolId symbol, const Location& position) const;
};

// Also writes Node::type_annotation. The tree structure is not changed.
TypeCheckResult check_types(Node& program, const ResolutionResult& resolution);

} // namespace bminor
