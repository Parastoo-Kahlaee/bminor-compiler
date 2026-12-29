#include "bminor/resolver.hpp"

#include <algorithm>
#include <stdexcept>

namespace bminor {

std::string_view resolution_code_name(ResolutionCode code) {
    switch (code) {
    case ResolutionCode::UndefinedSymbol: return "undefined-symbol";
    case ResolutionCode::DuplicateDeclaration: return "duplicate-declaration";
    case ResolutionCode::Shadowing: return "shadowing";
    case ResolutionCode::UnusedVariable: return "unused-variable";
    }
    return "unknown";
}

std::string_view resolution_severity_name(ResolutionSeverity severity) {
    switch (severity) {
    case ResolutionSeverity::Error: return "error";
    case ResolutionSeverity::Warning: return "warning";
    case ResolutionSeverity::Info: return "info";
    }
    return "unknown";
}

bool ResolutionResult::has_errors() const {
    return std::any_of(diagnostics.begin(), diagnostics.end(), [](const auto& diagnostic) {
        return diagnostic.severity == ResolutionSeverity::Error;
    });
}

std::optional<SymbolId> ResolutionResult::binding(const Node& node) const {
    const auto found = bindings.find(&node);
    return found == bindings.end() ? std::nullopt : std::optional<SymbolId>{found->second};
}

std::optional<SymbolId> ResolutionResult::symbol_at(const Location& at) const {
    for (const auto& [node, id] : bindings) if (contains(node->span, at)) return id;
    return std::nullopt;
}

namespace {

Span source_span(const Node& program) {
    auto span = program.span;
    span.begin = {span.begin.file, 1, 1, 0};
    return span;
}

class Resolver {
public:
    explicit Resolver(const Node& program) : result_{SymbolTable(source_span(program)), {}, {}, {}} {}

    ResolutionResult run(const Node& program) {
        result_.node_scopes[&program] = 0;
        // Collect global names first without granting visibility before declarations.
        for (const auto& node : program.children) declare(*node, 0);
        for (const auto& node : program.children) declaration(*node, 0, true);
        for (const auto& symbol : result_.table.symbols()) {
            if (symbol.kind == SymbolKind::Variable && !symbol.is_used)
                emit(symbol.declarations.front().name_span, ResolutionSeverity::Info,
                     ResolutionCode::UnusedVariable, "variable '" + symbol.name + "' is never read");
        }
        std::stable_sort(result_.diagnostics.begin(), result_.diagnostics.end(), [](const auto& a, const auto& b) {
            if (a.span.begin.offset != b.span.begin.offset) return a.span.begin.offset < b.span.begin.offset;
            return a.severity < b.severity;
        });
        return std::move(result_);
    }

private:
    ResolutionResult result_;

    void emit(Span span, ResolutionSeverity severity, ResolutionCode code, std::string message,
              std::optional<Span> related = std::nullopt) {
        result_.diagnostics.push_back({std::move(span), severity, code, std::move(message), std::move(related)});
    }

    std::optional<SymbolId> declare(const Node& node, ScopeId scope) {
        const auto& name = *node.children.at(0);
        const auto& type = *node.children.at(1);
        const auto kind = node.kind == NodeKind::Param ? SymbolKind::Parameter :
                          node.kind == NodeKind::FuncDecl ? SymbolKind::Function : SymbolKind::Variable;
        const bool definition = kind == SymbolKind::Function && node.children.size() == 3;
        Declaration decl{&node, name.span, type.span.end, declared_type(type), std::nullopt, definition};
        if (type.text == "function") decl.signature = function_signature(type);
        if (const auto previous = result_.table.local(scope, name.text)) {
            auto& symbol = result_.table.symbol(*previous);
            if (kind == SymbolKind::Function && symbol.kind == SymbolKind::Function &&
                !(definition && symbol.implementation_loc)) {
                // Keep every signature for the type checker's compatibility pass.
                symbol.declarations.push_back(decl);
                if (definition) symbol.implementation_loc = name.span.begin;
                result_.bindings[&name] = *previous;
                return previous;
            }
            emit(name.span, ResolutionSeverity::Error, ResolutionCode::DuplicateDeclaration,
                 "duplicate declaration of '" + name.text + "' in the same scope",
                 symbol.declarations.front().name_span);
            return std::nullopt;
        }
        const auto parent = result_.table.scope(scope).parent;
        if (parent && result_.table.scope(scope).kind != ScopeKind::Prototype) {
            if (const auto hidden = result_.table.lookup(*parent, name.text, name.span.begin))
                emit(name.span, ResolutionSeverity::Warning, ResolutionCode::Shadowing,
                     "'" + name.text + "' shadows an outer declaration",
                     result_.table.symbol(*hidden).declarations.front().name_span);
        }
        Symbol symbol{};
        symbol.name = name.text;
        symbol.kind = kind;
        symbol.type = decl.type;
        symbol.definition_loc = name.span.begin;
        symbol.signature = decl.signature;
        symbol.is_initialized = kind != SymbolKind::Variable || scope == 0 ||
                                type.text == "array" || node.children.size() == 3;
        symbol.declarations.push_back(std::move(decl));
        if (definition) symbol.implementation_loc = name.span.begin;
        const auto id = result_.table.insert(scope, std::move(symbol));
        result_.bindings[&name] = *id;
        return id;
    }

    void parameters(const Node& type, ScopeId scope) {
        result_.node_scopes[&type] = scope;
        for (std::size_t i = 1; i < type.children.size(); ++i) {
            const auto& parameter = *type.children[i];
            result_.node_scopes[&parameter] = scope;
            resolve_type(*parameter.children[1], scope);
            declare(parameter, scope);
        }
    }

    void resolve_type(const Node& type, ScopeId scope) {
        result_.node_scopes[&type] = scope;
        if (type.text == "array") {
            if (type.children.size() == 2) expression(*type.children[0], scope);
            resolve_type(*type.children.back(), scope);
        } else if (type.text == "function") {
            const auto prototype = result_.table.add_scope(ScopeKind::Prototype, scope, type.span);
            parameters(type, prototype);
        }
    }

    void declaration(const Node& node, ScopeId scope, bool collected = false) {
        result_.node_scopes[&node] = scope;
        if (!collected) declare(node, scope);
        const auto& type = *node.children[1];
        if (node.kind == NodeKind::FuncDecl) {
            const bool definition = node.children.size() == 3;
            const Span extent{type.span.begin, definition ? node.children[2]->span.end : node.span.end};
            const auto inner = result_.table.add_scope(definition ? ScopeKind::Function : ScopeKind::Prototype,
                                                       scope, extent, definition && node.children[2]->open_ended);
            parameters(type, inner);
            if (definition) block(*node.children[2], inner, false);
        } else {
            resolve_type(type, scope);
            if (node.children.size() == 3) expression(*node.children[2], scope);
        }
    }

    void block(const Node& node, ScopeId scope, bool nested = true) {
        if (nested) scope = result_.table.add_scope(ScopeKind::Block, scope, node.span, node.open_ended);
        result_.node_scopes[&node] = scope;
        for (const auto& child : node.children) statement(*child, scope);
    }

    void statement(const Node& node, ScopeId scope) {
        result_.node_scopes[&node] = scope;
        switch (node.kind) {
        case NodeKind::VarDecl: case NodeKind::FuncDecl: declaration(node, scope); return;
        case NodeKind::BlockStmt: block(node, scope); return;
        case NodeKind::ErrorStmt: case NodeKind::EmptyStmt: return;
        case NodeKind::IfStmt:
            expression(*node.children[0], scope);
            for (std::size_t i = 1; i < node.children.size(); ++i) statement(*node.children[i], scope);
            return;
        case NodeKind::ForStmt:
            for (std::size_t i = 0; i < 3; ++i) expression(*node.children[i], scope);
            statement(*node.children[3], scope);
            return;
        default:
            for (const auto& child : node.children) expression(*child, scope);
        }
    }

    void expression(const Node& node, ScopeId scope, AccessKind access = AccessKind::Read) {
        result_.node_scopes[&node] = scope;
        switch (node.kind) {
        case NodeKind::Identifier: {
            const auto id = result_.table.lookup(scope, node.text, node.span.begin);
            if (!id) {
                emit(node.span, ResolutionSeverity::Error, ResolutionCode::UndefinedSymbol,
                     "undefined symbol '" + node.text + "'");
                return;
            }
            result_.bindings[&node] = *id;
            auto& symbol = result_.table.symbol(*id);
            symbol.references.push_back({node.span, access});
            symbol.is_used = symbol.is_used || access != AccessKind::Write;
            return;
        }
        case NodeKind::AssignExpr:
            expression(*node.children[0], scope, AccessKind::Write);
            expression(*node.children[1], scope);
            return;
        case NodeKind::PostfixExpr:
            expression(*node.children[0], scope, AccessKind::ReadWrite);
            return;
        case NodeKind::GroupExpr:
            expression(*node.children[0], scope, access);
            return;
        case NodeKind::IndexExpr:
            expression(*node.children[0], scope, access);
            expression(*node.children[1], scope);
            return;
        case NodeKind::ErrorStmt: case NodeKind::EmptyStmt: return;
        default:
            for (const auto& child : node.children) expression(*child, scope);
        }
    }
};
}

ResolutionResult resolve(const Node& program) {
    if (program.kind != NodeKind::Program) throw std::invalid_argument("resolver requires a program AST");
    return Resolver(program).run(program);
}

} // namespace bminor
