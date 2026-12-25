#pragma once

#include "bminor/symbol.hpp"

namespace bminor {

enum class ResolutionSeverity { Error, Warning, Info };
enum class ResolutionCode { UndefinedSymbol, DuplicateDeclaration, Shadowing, UnusedVariable };

struct ResolutionDiagnostic {
    Span span;
    ResolutionSeverity severity;
    ResolutionCode code;
    std::string message;
    std::optional<Span> related_span;
};

struct ResolutionResult {
    SymbolTable table;
    // Both declaration-name and reference Identifier nodes map to stable IDs.
    std::unordered_map<const Node*, SymbolId> bindings;
    std::unordered_map<const Node*, ScopeId> node_scopes;
    std::vector<ResolutionDiagnostic> diagnostics;

    bool has_errors() const;
    std::optional<SymbolId> binding(const Node& identifier) const;
    std::optional<SymbolId> symbol_at(const Location& position) const;
};

// Resolves a Parser::parse() Program, including recovered partial trees.
// The result borrows AST nodes; parsing remains independent of semantics.
ResolutionResult resolve(const Node& program);
std::string_view resolution_code_name(ResolutionCode code);
std::string_view resolution_severity_name(ResolutionSeverity severity);

} // namespace bminor
