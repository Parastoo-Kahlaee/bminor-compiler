#include "bminor/initialization.hpp"

#include <stdexcept>
#include <unordered_set>
#include <utility>

namespace bminor {
namespace {

// Forward "must" analysis. A state is the set of symbols assigned on every path
// to the current program point; nullopt means the point is unreachable.
using Assigned = std::unordered_set<SymbolId>;
using State = std::optional<Assigned>;

State join(const State& left, const State& right) {
    if (!left) return right;
    if (!right) return left;
    Assigned both;
    for (const auto id : *left)
        if (right->count(id)) both.insert(id);
    return both;
}

const Node& ungroup(const Node& node) {
    return node.kind == NodeKind::GroupExpr ? ungroup(*node.children[0]) : node;
}

bool always_true(const Node& condition) {
    const auto& node = ungroup(condition);
    return node.kind == NodeKind::EmptyStmt ||
           (node.kind == NodeKind::BooleanLiteral && node.text == "true");
}

class Analysis {
public:
    explicit Analysis(const ResolutionResult& resolution) : resolution_(resolution) {}

    std::vector<SemanticDiagnostic> run(const Node& program) {
        for (const auto& node : program.children) {
            if (node->kind != NodeKind::FuncDecl || node->children.size() != 3) continue;
            state_ = Assigned{};
            statement(*node->children[2]);
        }
        sort_diagnostics(diagnostics_);
        return std::move(diagnostics_);
    }

private:
    const ResolutionResult& resolution_;
    std::vector<SemanticDiagnostic> diagnostics_;
    State state_;

    // Parameters, globals and arrays are initialized by the language, so only
    // local scalar variables are tracked.
    std::optional<SymbolId> tracked(const Node& identifier) const {
        const auto id = resolution_.binding(identifier);
        if (!id) return std::nullopt;
        const auto& symbol = resolution_.table.symbol(*id);
        if (symbol.kind != SymbolKind::Variable || symbol.scope == 0 ||
            symbol.type.syntax->text == "array") return std::nullopt;
        return id;
    }

    void read(const Node& identifier) {
        const auto id = tracked(identifier);
        if (!id || !state_ || state_->count(*id)) return;
        const auto& symbol = resolution_.table.symbol(*id);
        diagnostics_.push_back({identifier.span, ResolutionSeverity::Warning,
                                SemanticCode::UseBeforeInitialization,
                                "'" + symbol.name + "' may be used before initialization",
                                symbol.declarations.front().name_span});
    }

    void write(const Node& identifier) {
        const auto id = tracked(identifier);
        if (id && state_) state_->insert(*id);
    }

    void expression(const Node& node) {
        switch (node.kind) {
        case NodeKind::Identifier: read(node); return;
        case NodeKind::AssignExpr: {
            const auto& target = ungroup(*node.children[0]);
            if (target.kind == NodeKind::Identifier) {
                expression(*node.children[1]);  // x = x reads before writing.
                write(target);
            } else {
                expression(target);
                expression(*node.children[1]);
            }
            return;
        }
        case NodeKind::PostfixExpr: {
            expression(*node.children[0]);
            const auto& target = ungroup(*node.children[0]);
            if (target.kind == NodeKind::Identifier) write(target);
            return;
        }
        case NodeKind::BinaryExpr:
            expression(*node.children[0]);
            if (node.text == "&&" || node.text == "||") {
                // The right side may be skipped: check it, keep nothing from it.
                const State before = state_;
                expression(*node.children[1]);
                state_ = before;
            } else {
                expression(*node.children[1]);
            }
            return;
        default:
            for (const auto& child : node.children) expression(*child);
        }
    }

    void declaration(const Node& node) {
        if (node.kind != NodeKind::VarDecl) return;  // Local prototypes.
        const auto id = tracked(*node.children[0]);
        // Every execution of a declaration creates a fresh variable, and it is
        // already in scope inside its own initializer.
        if (id && state_) state_->erase(*id);
        if (node.children.size() < 3) return;
        expression(*node.children[2]);
        write(*node.children[0]);
    }

    void statement(const Node& node) {
        switch (node.kind) {
        case NodeKind::VarDecl: case NodeKind::FuncDecl: declaration(node); return;
        case NodeKind::BlockStmt:
            for (const auto& child : node.children) statement(*child);
            return;
        case NodeKind::IfStmt: {
            expression(*node.children[0]);
            const State before = state_;
            statement(*node.children[1]);
            const State then_state = std::move(state_);
            state_ = before;
            if (node.children.size() == 3) statement(*node.children[2]);
            state_ = join(then_state, state_);
            return;
        }
        case NodeKind::ForStmt: {
            expression(*node.children[0]);
            expression(*node.children[1]);
            // The exit state is the one after the first test (zero iterations).
            // Later iterations can only add assignments, so no fixed point is needed.
            const State exit = always_true(*node.children[1]) ? State{} : state_;
            statement(*node.children[3]);
            expression(*node.children[2]);  // The step runs after the body.
            state_ = exit;
            return;
        }
        case NodeKind::ReturnStmt:
            for (const auto& child : node.children) expression(*child);
            state_.reset();
            return;
        case NodeKind::PrintStmt: case NodeKind::ExprStmt:
            for (const auto& child : node.children) expression(*child);
            return;
        default: return;  // EmptyStmt and ErrorStmt.
        }
    }
};

} // namespace

std::vector<SemanticDiagnostic> check_initialization(const Node& program,
                                                     const ResolutionResult& resolution) {
    if (program.kind != NodeKind::Program)
        throw std::invalid_argument("initialization analysis requires a program AST");
    return Analysis(resolution).run(program);
}

} // namespace bminor
