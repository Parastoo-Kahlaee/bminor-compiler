#include "bminor/type_checker.hpp"

#include <limits>
#include <stdexcept>
#include <utility>

namespace bminor {

bool TypeCheckResult::has_errors() const { return bminor::has_errors(diagnostics); }

TypePtr TypeCheckResult::type_of(const Node& expression) const {
    const auto found = expression_types.find(&expression);
    return found == expression_types.end() ? nullptr : found->second;
}

TypePtr TypeCheckResult::type_at(const SymbolTable& table, SymbolId symbol,
                                 const Location& position) const {
    const auto* declaration = table.declaration_at(symbol, position);
    if (!declaration) return nullptr;
    const auto found = declaration_types.find(declaration->syntax);
    return found == declaration_types.end() ? nullptr : found->second;
}

namespace {

constexpr auto int_max = std::numeric_limits<std::int64_t>::max();

// Returns nullopt when the digits do not fit in a signed 64-bit integer.
std::optional<std::int64_t> parse_integer(const std::string& text) {
    std::int64_t value = 0;
    for (const char c : text) {
        const int digit = c - '0';
        if (value > (int_max - digit) / 10) return std::nullopt;
        value = value * 10 + digit;
    }
    return value;
}

// Compile-time evaluation for array sizes. Overflow and division by zero are
// reported to the caller as "not a constant".
std::optional<std::int64_t> evaluate(const Node& node) {
    if (node.kind == NodeKind::IntegerLiteral) return parse_integer(node.text);
    if (node.kind == NodeKind::GroupExpr) return evaluate(*node.children[0]);
    if (node.kind == NodeKind::UnaryExpr && node.text == "-") {
        const auto value = evaluate(*node.children[0]);
        if (!value || *value == std::numeric_limits<std::int64_t>::min()) return std::nullopt;
        return -*value;
    }
    if (node.kind != NodeKind::BinaryExpr) return std::nullopt;
    const auto left = evaluate(*node.children[0]);
    const auto right = evaluate(*node.children[1]);
    if (!left || !right) return std::nullopt;
    const auto a = *left, b = *right;
    std::int64_t result = 0;
    if (node.text == "+") return __builtin_add_overflow(a, b, &result) ? std::nullopt : std::optional(result);
    if (node.text == "-") return __builtin_sub_overflow(a, b, &result) ? std::nullopt : std::optional(result);
    if (node.text == "*") return __builtin_mul_overflow(a, b, &result) ? std::nullopt : std::optional(result);
    if (node.text == "/" || node.text == "%") {
        if (b == 0 || (b == -1 && a == std::numeric_limits<std::int64_t>::min())) return std::nullopt;
        return node.text == "/" ? a / b : a % b;
    }
    if (node.text == "^") {
        if (b < 0) return std::nullopt;
        if (a == 0 || a == 1) return b == 0 ? 1 : a;
        if (a == -1) return b % 2 ? -1 : 1;
        result = 1;
        // |a| >= 2 overflows within 64 steps, so this loop is bounded.
        for (std::int64_t i = 0; i < b; ++i)
            if (__builtin_mul_overflow(result, a, &result)) return std::nullopt;
        return result;
    }
    return std::nullopt;
}

bool is_constant(const Node& node) {
    switch (node.kind) {
    case NodeKind::IntegerLiteral: case NodeKind::BooleanLiteral:
    case NodeKind::StringLiteral: case NodeKind::CharLiteral: return true;
    case NodeKind::GroupExpr: case NodeKind::UnaryExpr:
    case NodeKind::BinaryExpr: case NodeKind::InitList:
        for (const auto& child : node.children)
            if (!is_constant(*child)) return false;
        return true;
    default: return false;
    }
}

const Node& ungroup(const Node& node) {
    return node.kind == NodeKind::GroupExpr ? ungroup(*node.children[0]) : node;
}

class Checker {
public:
    explicit Checker(const ResolutionResult& resolution) : resolution_(resolution) {}

    TypeCheckResult run(Node& program) {
        for (auto& node : program.children) declaration(*node, true);
        collect_symbol_types();
        check_signatures();
        sort_diagnostics(result_.diagnostics);
        return std::move(result_);
    }

private:
    const ResolutionResult& resolution_;
    TypeCheckResult result_;
    // Type syntax nodes are built once, so their diagnostics are reported once.
    std::unordered_map<const Node*, TypePtr> syntax_types_;
    TypePtr return_type_;  // Result type of the function body being checked.

    const TypePtr integer_ = make_scalar(TypeKind::Integer);
    const TypePtr boolean_ = make_scalar(TypeKind::Boolean);
    const TypePtr char_ = make_scalar(TypeKind::Char);
    const TypePtr string_ = make_scalar(TypeKind::String);
    const TypePtr void_ = make_scalar(TypeKind::Void);
    const TypePtr error_ = make_scalar(TypeKind::Error);

    void emit(const Span& span, SemanticCode code, std::string message,
              std::optional<Span> related = std::nullopt) {
        result_.diagnostics.push_back(
            {span, ResolutionSeverity::Error, code, std::move(message), std::move(related)});
    }

    TypePtr record(Node& node, TypePtr type) {
        node.type_annotation = to_string(type);
        result_.expression_types[&node] = type;
        return type;
    }

    // ---- Types from declaration syntax ----

    TypePtr build(Node& syntax, bool parameter) {
        const auto found = syntax_types_.find(&syntax);
        if (found != syntax_types_.end()) return found->second;
        TypePtr type = error_;
        if (syntax.text == "integer") type = integer_;
        else if (syntax.text == "boolean") type = boolean_;
        else if (syntax.text == "char") type = char_;
        else if (syntax.text == "string") type = string_;
        else if (syntax.text == "void") type = void_;
        else if (syntax.text == "array") {
            std::optional<std::int64_t> size;
            if (syntax.children.size() == 2) size = array_size(*syntax.children[0], parameter);
            auto& element_syntax = *syntax.children.back();
            auto element = build(element_syntax, parameter);
            if (element->kind == TypeKind::Function) {
                emit(element_syntax.span, SemanticCode::InvalidElementType,
                     "arrays of functions are not supported");
                element = error_;
            }
            type = make_array(std::move(element), size);
        } else if (syntax.text == "function") {
            auto result = build(*syntax.children[0], false);
            std::vector<TypePtr> parameters;
            for (std::size_t i = 1; i < syntax.children.size(); ++i) {
                auto& param = *syntax.children[i];
                auto param_type = build(*param.children[1], true);
                result_.declaration_types[&param] = param_type;
                parameters.push_back(std::move(param_type));
            }
            type = make_function(std::move(result), std::move(parameters));
        }
        syntax_types_[&syntax] = type;
        return type;
    }

    std::optional<std::int64_t> array_size(Node& node, bool parameter) {
        const auto reported = result_.diagnostics.size();
        const auto type = expression(node);
        if (is_error(type) || result_.diagnostics.size() != reported) return Type::invalid_size;
        if (type->kind != TypeKind::Integer) {
            emit(node.span, SemanticCode::InvalidArraySize,
                 "array size must be integer, found " + to_string(type));
            return Type::invalid_size;
        }
        const auto value = evaluate(node);
        if (value && *value > 0) return value;
        // A parameter bound such as array [n] depends on the call: leave it open.
        if (!value && parameter && !is_constant(node)) return std::nullopt;
        emit(node.span, SemanticCode::InvalidArraySize,
             "array size must be a positive integer constant");
        return Type::invalid_size;
    }

    // ---- Declarations and initializers ----

    void declaration(Node& node, bool global) {
        auto& syntax = *node.children[1];
        const auto type = build(syntax, false);
        result_.declaration_types[&node] = type;
        if (node.kind == NodeKind::FuncDecl) {
            if (global && node.children[0]->text == "main" && type->element->kind != TypeKind::Integer)
                emit(syntax.children[0]->span, SemanticCode::MainSignature,
                     "'main' must return integer");
            if (node.children.size() == 3) {
                const auto enclosing = return_type_;
                return_type_ = type->element;
                statement(*node.children[2]);
                return_type_ = enclosing;
            }
            return;
        }
        if (node.children.size() < 3) return;
        auto& value = *node.children[2];
        initializer(value, type);
        if (global && !unknown(value) && !is_constant(value))
            emit(value.span, SemanticCode::NonConstantInitializer,
                 "global initializer must be a constant expression");
    }

    // True if part of an initializer already has an unknown type.
    bool unknown(const Node& node) const {
        if (node.kind == NodeKind::InitList) {
            for (const auto& child : node.children)
                if (unknown(*child)) return true;
            return false;
        }
        return is_error(result_.type_of(node));
    }

    void initializer(Node& node, const TypePtr& expected) {
        if (node.kind == NodeKind::InitList) {
            if (expected->kind != TypeKind::Array) {
                if (!is_error(expected))
                    emit(node.span, SemanticCode::InvalidInitializer,
                         "initializer list cannot initialize " + to_string(expected));
                for (auto& child : node.children) initializer(*child, error_);
                record(node, error_);
                return;
            }
            if (expected->size && *expected->size != Type::invalid_size &&
                static_cast<std::uint64_t>(*expected->size) != node.children.size())
                emit(node.span, SemanticCode::InvalidInitializer,
                     "expected " + std::to_string(*expected->size) + " initializers, found " +
                     std::to_string(node.children.size()));
            for (auto& child : node.children) initializer(*child, expected->element);
            record(node, expected);
            return;
        }
        const auto actual = expression(node);
        if (contains_error(expected) || contains_error(actual)) return;
        if (expected->kind == TypeKind::Array)
            emit(node.span, SemanticCode::InvalidInitializer,
                 "an array must be initialized with a list in braces");
        else if (!same_type(expected, actual))
            emit(node.span, SemanticCode::TypeMismatch,
                 "cannot initialize " + to_string(expected) + " with " + to_string(actual));
    }

    // ---- Statements ----

    void condition(Node& node) {
        const auto type = expression(node);
        if (!is_error(type) && type->kind != TypeKind::Boolean)
            emit(node.span, SemanticCode::NonBooleanCondition,
                 "condition must be boolean, found " + to_string(type));
    }

    void statement(Node& node) {
        switch (node.kind) {
        case NodeKind::VarDecl: case NodeKind::FuncDecl: declaration(node, false); return;
        case NodeKind::BlockStmt:
            for (auto& child : node.children) statement(*child);
            return;
        case NodeKind::IfStmt:
            condition(*node.children[0]);
            for (std::size_t i = 1; i < node.children.size(); ++i) statement(*node.children[i]);
            return;
        case NodeKind::ForStmt:
            if (node.children[0]->kind != NodeKind::EmptyStmt) expression(*node.children[0]);
            if (node.children[1]->kind != NodeKind::EmptyStmt) condition(*node.children[1]);
            if (node.children[2]->kind != NodeKind::EmptyStmt) expression(*node.children[2]);
            statement(*node.children[3]);
            return;
        case NodeKind::ReturnStmt: return_statement(node); return;
        case NodeKind::PrintStmt:
            for (auto& child : node.children) {
                const auto type = expression(*child);
                if (!is_error(type) && (type->kind == TypeKind::Void || type->kind == TypeKind::Array ||
                                        type->kind == TypeKind::Function))
                    emit(child->span, SemanticCode::InvalidPrint, "cannot print " + to_string(type));
            }
            return;
        case NodeKind::ExprStmt: expression(*node.children[0]); return;
        default: return;  // EmptyStmt and ErrorStmt.
        }
    }

    void return_statement(Node& node) {
        const auto actual = node.children.empty() ? void_ : expression(*node.children[0]);
        if (!return_type_ || is_error(actual)) return;
        if (return_type_->kind == TypeKind::Void) {
            if (!node.children.empty())
                emit(node.span, SemanticCode::ReturnType, "a void function cannot return a value");
        } else if (node.children.empty()) {
            emit(node.span, SemanticCode::ReturnType,
                 "return requires a value of type " + to_string(return_type_));
        } else if (!same_type(return_type_, actual)) {
            emit(node.children[0]->span, SemanticCode::ReturnType,
                 "expected return type " + to_string(return_type_) + ", found " + to_string(actual));
        }
    }

    // ---- Expressions ----

    TypePtr expression(Node& node) {
        switch (node.kind) {
        case NodeKind::IntegerLiteral:
            if (!parse_integer(node.text))
                emit(node.span, SemanticCode::IntegerOverflow,
                     "integer literal does not fit in 64 bits");
            return record(node, integer_);
        case NodeKind::BooleanLiteral: return record(node, boolean_);
        case NodeKind::CharLiteral: return record(node, char_);
        case NodeKind::StringLiteral: return record(node, string_);
        case NodeKind::Identifier: return record(node, identifier(node));
        case NodeKind::GroupExpr: return record(node, expression(*node.children[0]));
        case NodeKind::UnaryExpr: return record(node, unary(node));
        case NodeKind::PostfixExpr: return record(node, postfix(node));
        case NodeKind::BinaryExpr: return record(node, binary(node));
        case NodeKind::AssignExpr: return record(node, assignment(node));
        case NodeKind::IndexExpr: return record(node, index(node));
        case NodeKind::CallExpr: return record(node, call(node));
        default: return record(node, error_);
        }
    }

    TypePtr identifier(Node& node) {
        const auto id = resolution_.binding(node);
        if (!id) return error_;  // The resolver already reported it.
        const auto* declaration = resolution_.table.declaration_at(*id, node.span.begin);
        if (!declaration) return error_;
        // A visible declaration precedes its use, so its type is already built.
        const auto found = result_.declaration_types.find(declaration->syntax);
        return found == result_.declaration_types.end() ? error_ : found->second;
    }

    // Reports an operand of the wrong kind; returns false if the result is unknown.
    bool require(const Node& node, const TypePtr& actual, TypeKind wanted, const std::string& op) {
        if (is_error(actual)) return false;
        if (actual->kind == wanted) return true;
        emit(node.span, SemanticCode::InvalidOperand,
             "operator '" + op + "' requires " + to_string(make_scalar(wanted)) +
             ", found " + to_string(actual));
        return false;
    }

    TypePtr unary(Node& node) {
        auto& operand = *node.children[0];
        // -9223372036854775808 is valid although its literal alone is not.
        if (node.text == "-" && operand.kind == NodeKind::IntegerLiteral) {
            const auto digits = operand.text.substr(std::min(operand.text.find_first_not_of('0'), operand.text.size()));
            if (digits == "9223372036854775808") {
                record(operand, integer_);
                return integer_;
            }
        }
        const auto type = expression(operand);
        const auto wanted = node.text == "!" ? TypeKind::Boolean : TypeKind::Integer;
        if (!require(operand, type, wanted, node.text)) return error_;
        return type;
    }

    bool assignable(const Node& target, const TypePtr& type) {
        const auto& place = ungroup(target);
        bool lvalue = place.kind == NodeKind::IndexExpr;
        if (place.kind == NodeKind::Identifier) {
            const auto id = resolution_.binding(place);
            if (!id) return false;  // Already reported as undefined.
            lvalue = resolution_.table.symbol(*id).kind != SymbolKind::Function;
        }
        if (is_error(type)) return false;
        if (!lvalue) {
            emit(target.span, SemanticCode::NotAssignable, "expression is not an assignable location");
            return false;
        }
        if (type->kind == TypeKind::Array || type->kind == TypeKind::Function) {
            emit(target.span, SemanticCode::NotAssignable, "cannot assign to " + to_string(type));
            return false;
        }
        return true;
    }

    TypePtr postfix(Node& node) {
        auto& operand = *node.children[0];
        const auto type = expression(operand);
        if (!require(operand, type, TypeKind::Integer, node.text)) return error_;
        return assignable(operand, type) ? integer_ : error_;
    }

    TypePtr assignment(Node& node) {
        auto& target = *node.children[0];
        const auto left = expression(target);
        const auto right = expression(*node.children[1]);
        if (!assignable(target, left)) return error_;
        if (!same_type(left, right))
            emit(node.children[1]->span, SemanticCode::TypeMismatch,
                 "cannot assign " + to_string(right) + " to " + to_string(left));
        return left;  // The target type is known even if the value was wrong.
    }

    TypePtr binary(Node& node) {
        auto& a = *node.children[0];
        auto& b = *node.children[1];
        const auto left = expression(a);
        const auto right = expression(b);
        const auto& op = node.text;
        if (op == "==" || op == "!=") {
            if (contains_error(left) || contains_error(right)) return boolean_;
            const bool comparable = left->kind != TypeKind::Void && left->kind != TypeKind::Array &&
                                    left->kind != TypeKind::Function;
            if (!comparable || !same_type(left, right))
                emit(node.span, SemanticCode::InvalidOperand,
                     "operator '" + op + "' cannot compare " + to_string(left) + " and " + to_string(right));
            return boolean_;
        }
        const bool logical = op == "&&" || op == "||";
        const bool ordering = op == "<" || op == "<=" || op == ">" || op == ">=";
        const auto wanted = logical ? TypeKind::Boolean : TypeKind::Integer;
        const bool left_ok = require(a, left, wanted, op);
        const bool right_ok = require(b, right, wanted, op);
        // Comparisons and logical operators always yield boolean.
        if (logical || ordering) return boolean_;
        return left_ok && right_ok ? integer_ : error_;
    }

    TypePtr index(Node& node) {
        auto& base = *node.children[0];
        const auto array = expression(base);
        const auto position = expression(*node.children[1]);
        if (!is_error(position) && position->kind != TypeKind::Integer)
            emit(node.children[1]->span, SemanticCode::InvalidIndex,
                 "array index must be integer, found " + to_string(position));
        if (is_error(array)) return error_;
        if (array->kind != TypeKind::Array) {
            emit(base.span, SemanticCode::InvalidIndex, "cannot index " + to_string(array));
            return error_;
        }
        return array->element;
    }

    TypePtr call(Node& node) {
        auto& callee = *node.children[0];
        // identifier() selects the declaration visible at this position.
        const auto function = expression(callee);
        std::vector<TypePtr> arguments;
        for (std::size_t i = 1; i < node.children.size(); ++i)
            arguments.push_back(expression(*node.children[i]));
        if (is_error(function)) return error_;
        if (function->kind != TypeKind::Function) {
            emit(callee.span, SemanticCode::NotCallable, "cannot call " + to_string(function));
            return error_;
        }
        if (arguments.size() != function->parameters.size()) {
            emit(node.span, SemanticCode::ArgumentCount,
                 "expected " + std::to_string(function->parameters.size()) + " arguments, found " +
                 std::to_string(arguments.size()));
            return function->element;
        }
        for (std::size_t i = 0; i < arguments.size(); ++i) {
            const auto& expected = function->parameters[i];
            if (!contains_error(arguments[i]) && !accepts(expected, arguments[i]))
                emit(node.children[i + 1]->span, SemanticCode::ArgumentType,
                     "argument " + std::to_string(i + 1) + ": expected " + to_string(expected) +
                     ", found " + to_string(arguments[i]));
        }
        return function->element;
    }

    // ---- Whole-program results ----

    void collect_symbol_types() {
        for (const auto& symbol : resolution_.table.symbols()) {
            const auto found = result_.declaration_types.find(symbol.declarations.front().syntax);
            result_.symbol_types.push_back(found == result_.declaration_types.end() ? error_ : found->second);
        }
    }

    void check_signatures() {
        for (const auto& symbol : resolution_.table.symbols()) {
            if (symbol.kind != SymbolKind::Function) continue;
            const auto& first = symbol.declarations.front();
            const auto expected = result_.symbol_types[symbol.id];
            for (std::size_t i = 1; i < symbol.declarations.size(); ++i) {
                const auto& later = symbol.declarations[i];
                const auto found = result_.declaration_types.find(later.syntax);
                if (found == result_.declaration_types.end() || same_type(expected, found->second)) continue;
                emit(later.name_span, SemanticCode::SignatureMismatch,
                     "'" + symbol.name + "' is declared as " + to_string(found->second) +
                     " but was previously " + to_string(expected), first.name_span);
            }
        }
    }
};

} // namespace

TypeCheckResult check_types(Node& program, const ResolutionResult& resolution) {
    if (program.kind != NodeKind::Program) throw std::invalid_argument("type checker requires a program AST");
    return Checker(resolution).run(program);
}

} // namespace bminor
