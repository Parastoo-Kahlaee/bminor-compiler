#pragma once

#include "bminor/ast.hpp"

#include <optional>
#include <unordered_map>

namespace bminor {

using SymbolId = std::size_t;
using ScopeId = std::size_t;

enum class SymbolKind { Variable, Function, Parameter };
enum class ScopeKind { Global, Function, Block, Prototype };
enum class AccessKind { Read, Write, ReadWrite };

// Non-owning syntax views: keep the parsed AST alive and unchanged.
struct DeclaredType {
    const Node* syntax = nullptr;
    std::string spelling;
};

struct FunctionSignature {
    DeclaredType return_type;
    std::vector<DeclaredType> parameter_types;
};

struct Declaration {
    const Node* syntax = nullptr;
    Span name_span;
    Location visible_from;
    DeclaredType type;
    std::optional<FunctionSignature> signature;
    bool is_definition = false;
};

struct Reference {
    Span span;
    AccessKind access = AccessKind::Read;
};

struct Symbol {
    SymbolId id;
    std::string name;
    SymbolKind kind;
    DeclaredType type;
    ScopeId scope;
    Location definition_loc;
    std::vector<Reference> references;
    std::optional<FunctionSignature> signature;
    // Declaration-time state only; definite assignment belongs to the flow pass.
    bool is_initialized = false;
    bool is_used = false;
    std::vector<Declaration> declarations;
    std::optional<Location> implementation_loc;
};

struct Scope {
    ScopeId id;
    ScopeKind kind;
    std::optional<ScopeId> parent;
    Span span;
    std::vector<ScopeId> children;
    std::vector<SymbolId> symbols;
    std::unordered_map<std::string, SymbolId> names;
    bool open_ended = false;
};

// All queries use filename and one-based line/column, not caller-supplied offsets.
bool precedes_or_equals(const Location& left, const Location& right);
bool contains(const Span& span, const Location& position);
DeclaredType declared_type(const Node& type);
FunctionSignature function_signature(const Node& type);
std::string_view symbol_kind_name(SymbolKind kind);
std::string_view scope_kind_name(ScopeKind kind);

class SymbolTable {
public:
    explicit SymbolTable(Span source_span);
    ScopeId add_scope(ScopeKind kind, ScopeId parent, Span span, bool open_ended = false);
    // Returns nullopt on a same-scope collision; never replaces a symbol.
    std::optional<SymbolId> insert(ScopeId scope, Symbol symbol);
    std::optional<SymbolId> local(ScopeId scope, const std::string& name) const;
    std::optional<SymbolId> lookup(ScopeId scope, const std::string& name,
                                   const Location& position) const;
    std::optional<ScopeId> scope_at(const Location& position) const;
    std::vector<SymbolId> visible_symbols(const Location& position) const;
    const Declaration* declaration_at(SymbolId symbol, const Location& position) const;

    const std::vector<Scope>& scopes() const { return scopes_; }
    const std::vector<Symbol>& symbols() const { return symbols_; }
    const Scope& scope(ScopeId id) const { return scopes_.at(id); }
    const Symbol& symbol(SymbolId id) const { return symbols_.at(id); }
    Symbol& symbol(SymbolId id) { return symbols_.at(id); }

private:
    std::vector<Scope> scopes_;
    std::vector<Symbol> symbols_;
};

} // namespace bminor
