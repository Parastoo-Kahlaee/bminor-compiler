#include "bminor/symbol.hpp"

#include <algorithm>
#include <stdexcept>
#include <unordered_set>

namespace bminor {

bool precedes_or_equals(const Location& a, const Location& b) {
    return a.file == b.file && (a.line < b.line || (a.line == b.line && a.column <= b.column));
}

bool contains(const Span& span, const Location& at) {
    return precedes_or_equals(span.begin, at) && precedes_or_equals(at, span.end) &&
           (at.line != span.end.line || at.column != span.end.column);
}

namespace {
std::string expression_text(const Node& node) {
    if (node.children.empty()) return node.text;
    if (node.kind == NodeKind::GroupExpr) return "(" + expression_text(*node.children[0]) + ")";
    if (node.kind == NodeKind::UnaryExpr) return node.text + expression_text(*node.children[0]);
    if (node.kind == NodeKind::PostfixExpr) return expression_text(*node.children[0]) + node.text;
    if (node.kind == NodeKind::BinaryExpr || node.kind == NodeKind::AssignExpr)
        return "(" + expression_text(*node.children[0]) + " " + node.text + " " +
               expression_text(*node.children[1]) + ")";
    if (node.kind == NodeKind::IndexExpr)
        return expression_text(*node.children[0]) + "[" + expression_text(*node.children[1]) + "]";
    if (node.kind == NodeKind::CallExpr) {
        std::string result = expression_text(*node.children[0]) + "(";
        for (std::size_t i = 1; i < node.children.size(); ++i) {
            if (i > 1) result += ", ";
            result += expression_text(*node.children[i]);
        }
        return result + ")";
    }
    return "<expression>";
}
}

DeclaredType declared_type(const Node& type) {
    if (type.kind != NodeKind::Type) throw std::invalid_argument("expected a type node");
    std::string text = type.text;
    if (text == "array") {
        const bool sized = type.children.size() == 2;
        text += " [" + (sized ? expression_text(*type.children[0]) : "") + "] " +
                declared_type(*type.children.back()).spelling;
    } else if (text == "function") {
        const auto signature = function_signature(type);
        text += " " + signature.return_type.spelling + " (";
        for (std::size_t i = 0; i < signature.parameter_types.size(); ++i) {
            if (i) text += ", ";
            text += signature.parameter_types[i].spelling;
        }
        text += ")";
    }
    return {&type, std::move(text)};
}

FunctionSignature function_signature(const Node& type) {
    if (type.kind != NodeKind::Type || type.text != "function")
        throw std::invalid_argument("expected a function type");
    FunctionSignature signature{declared_type(*type.children.at(0)), {}};
    for (std::size_t i = 1; i < type.children.size(); ++i)
        signature.parameter_types.push_back(declared_type(*type.children[i]->children.at(1)));
    return signature;
}

std::string_view symbol_kind_name(SymbolKind kind) {
    switch (kind) {
    case SymbolKind::Variable: return "variable";
    case SymbolKind::Function: return "function";
    case SymbolKind::Parameter: return "parameter";
    }
    return "unknown";
}

std::string_view scope_kind_name(ScopeKind kind) {
    switch (kind) {
    case ScopeKind::Global: return "global";
    case ScopeKind::Function: return "function";
    case ScopeKind::Block: return "block";
    case ScopeKind::Prototype: return "prototype";
    }
    return "unknown";
}

SymbolTable::SymbolTable(Span span) {
    scopes_.push_back({0, ScopeKind::Global, std::nullopt, std::move(span), {}, {}, {}});
}

ScopeId SymbolTable::add_scope(ScopeKind kind, ScopeId parent, Span span, bool open_ended) {
    const auto id = scopes_.size();
    scopes_.at(parent).children.push_back(id);
    scopes_.push_back({id, kind, parent, std::move(span), {}, {}, {}, open_ended});
    return id;
}

std::optional<SymbolId> SymbolTable::insert(ScopeId scope_id, Symbol symbol) {
    auto& scope = scopes_.at(scope_id);
    if (scope.names.count(symbol.name)) return std::nullopt;
    symbol.id = symbols_.size();
    symbol.scope = scope_id;
    scope.names.emplace(symbol.name, symbol.id);
    scope.symbols.push_back(symbol.id);
    symbols_.push_back(std::move(symbol));
    return symbols_.back().id;
}

std::optional<SymbolId> SymbolTable::local(ScopeId scope_id, const std::string& name) const {
    const auto& names = scopes_.at(scope_id).names;
    const auto found = names.find(name);
    if (found == names.end()) return std::nullopt;
    return found->second;
}

const Declaration* SymbolTable::declaration_at(SymbolId id, const Location& position) const {
    const Declaration* latest = nullptr;
    for (const auto& decl : symbol(id).declarations) {
        if (precedes_or_equals(decl.visible_from, position) &&
            (!latest || precedes_or_equals(latest->visible_from, decl.visible_from))) latest = &decl;
    }
    return latest;
}

std::optional<SymbolId> SymbolTable::lookup(ScopeId scope_id, const std::string& name,
                                          const Location& position) const {
    for (std::optional<ScopeId> current = scope_id; current; current = scope(*current).parent) {
        const auto found = local(*current, name);
        if (found && declaration_at(*found, position)) return found;
    }
    return std::nullopt;
}

std::optional<ScopeId> SymbolTable::scope_at(const Location& at) const {
    // EOF is a valid cursor position in the global scope, including an empty file.
    const auto& root = scope(0).span;
    if (!precedes_or_equals(root.begin, at) || !precedes_or_equals(at, root.end)) return std::nullopt;
    ScopeId current = 0;
    while (true) {
        const auto& children = scope(current).children;
        const auto found = std::find_if(children.begin(), children.end(), [&](ScopeId id) {
            const auto& child = scope(id);
            return contains(child.span, at) ||
                (child.open_ended && precedes_or_equals(child.span.end, at) &&
                 precedes_or_equals(at, child.span.end));
        });
        if (found == children.end()) return current;
        current = *found;
    }
}

std::vector<SymbolId> SymbolTable::visible_symbols(const Location& at) const {
    std::vector<SymbolId> result;
    std::unordered_set<std::string> seen;
    for (auto current = scope_at(at); current; current = scope(*current).parent) {
        for (auto id : scope(*current).symbols) {
            const auto& entry = symbol(id);
            if (declaration_at(id, at) && seen.insert(entry.name).second) result.push_back(id);
        }
    }
    std::sort(result.begin(), result.end(), [&](SymbolId a, SymbolId b) {
        return symbol(a).name < symbol(b).name;
    });
    return result;
}

} // namespace bminor
