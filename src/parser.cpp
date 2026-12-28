#include "bminor/parser.hpp"

#include <algorithm>
#include <utility>

namespace bminor {

Parser::Parser(const std::vector<Token>& tokens) {
    for (const auto& token : tokens) {
        if (!is_trivia(token.kind)) tokens_.push_back(token);
        if (token.kind == TokenKind::End) break;
    }
    if (tokens_.empty() || tokens_.back().kind != TokenKind::End) {
        const auto at = tokens_.empty() ? Location{} : tokens_.back().span.end;
        tokens_.push_back({TokenKind::End, "", {at, at}});
    }
}

Parser::DepthGuard::DepthGuard(Parser& parser) : parser_(parser) {
    if (parser_.depth_ >= depth_limit) parser_.fail("parser nesting limit exceeded");
    ++parser_.depth_;
}

Parser::DepthGuard::~DepthGuard() { --parser_.depth_; }

const Token& Parser::current(std::size_t distance) const {
    return tokens_[std::min(next_ + distance, tokens_.size() - 1)];
}

Token Parser::take() {
    Token token = current();
    if (token.kind != TokenKind::End) ++next_;
    return token;
}

bool Parser::match(TokenKind kind) {
    if (current().kind != kind) return false;
    take();
    return true;
}

Token Parser::expect(TokenKind kind, const std::string& description) {
    if (current().kind != kind) fail("expected " + description + ", found " +
                                   std::string(token_name(current().kind)));
    return take();
}

void Parser::fail(const std::string& message) {
    diagnostics_.push_back({current().span, "parser", message});
    throw ParseError{};
}

void Parser::append(Node& parent, NodePtr child) {
    if (child->height >= depth_limit) fail("AST nesting limit exceeded");
    parent.height = std::max(parent.height, child->height + 1);
    parent.children.push_back(std::move(child));
}

ParseResult Parser::parse() {
    auto root = std::make_unique<Node>(NodeKind::Program, current().span);
    while (current().kind != TokenKind::End) {
        const auto start = next_;
        try {
            append(*root, declaration(true));
        } catch (const ParseError&) {
            synchronize(false, start);
        }
    }
    root->span.end = current().span.end;
    return {std::move(root), std::move(diagnostics_)};
}

void Parser::synchronize(bool in_block, std::size_t attempt_start, bool stop_at_else) {
    std::size_t braces = 0;
    for (std::size_t i = attempt_start; i < next_; ++i) {
        if (tokens_[i].kind == TokenKind::LeftBrace) ++braces;
        if (tokens_[i].kind == TokenKind::RightBrace && braces > 0) --braces;
    }
    while (current().kind != TokenKind::End) {
        const auto kind = current().kind;
        if (braces == 0) {
            if (kind == TokenKind::KwElse && stop_at_else) return;
            if (kind == TokenKind::RightBrace) {
                if (!in_block) take();
                return;
            }
            if (match(TokenKind::Semicolon)) return;
            if (next_ > attempt_start) {
                if (kind == TokenKind::Identifier && current(1).kind == TokenKind::Colon) return;
                if (in_block && (kind == TokenKind::KwIf || kind == TokenKind::KwFor ||
                    kind == TokenKind::KwReturn || kind == TokenKind::KwPrint ||
                    kind == TokenKind::LeftBrace)) return;
            }
        }
        if (kind == TokenKind::LeftBrace) ++braces;
        if (kind == TokenKind::RightBrace && braces > 0) --braces;
        take();
    }
}

bool Parser::recover_header(std::size_t opening) {
    // Count a missing opening '(' virtually so nested calls do not end the header.
    std::size_t parentheses = tokens_[opening].kind == TokenKind::LeftParen ? 0 : 1;
    for (std::size_t i = opening; i < next_; ++i) {
        if (tokens_[i].kind == TokenKind::LeftParen) ++parentheses;
        if (tokens_[i].kind == TokenKind::RightParen && parentheses > 0) --parentheses;
    }
    while (current().kind != TokenKind::End) {
        const auto kind = current().kind;
        // A block can identify the body even when the header's ')' is missing.
        if (kind == TokenKind::LeftBrace) return true;
        if (kind == TokenKind::RightBrace || kind == TokenKind::KwElse ||
            kind == TokenKind::KwReturn || kind == TokenKind::KwPrint ||
            kind == TokenKind::KwIf || kind == TokenKind::KwFor ||
            (kind == TokenKind::Identifier && current(1).kind == TokenKind::Colon)) return false;
        if (kind == TokenKind::LeftParen) ++parentheses;
        if (kind == TokenKind::RightParen && parentheses > 0) --parentheses;
        take();
        if (parentheses == 0) return true;
    }
    return false;
}

NodePtr Parser::error_statement(std::size_t start, const std::string& text) {
    const auto begin = tokens_[start].span.begin;
    const auto end = next_ > start ? tokens_[next_ - 1].span.end : begin;
    return std::make_unique<Node>(NodeKind::ErrorStmt, Span{begin, end}, text);
}

NodePtr Parser::controlled_body(bool stop_at_else) {
    const auto start = next_;
    try {
        return statement(stop_at_else);
    } catch (const ParseError&) {
        synchronize(true, start, stop_at_else);
        return error_statement(start);
    }
}

NodePtr Parser::type(bool parameter) {
    DepthGuard guard(*this);
    const auto kind = current().kind;
    const bool scalar = is_type_name(kind) && kind != TokenKind::KwVoid;
    if (!scalar && kind != TokenKind::KwArray && kind != TokenKind::KwFunction)
        fail("expected a non-void type");

    const Token start = take();
    auto node = std::make_unique<Node>(NodeKind::Type, start.span, start.lexeme);
    if (scalar) return node;
    if (kind == TokenKind::KwArray) {
        expect(TokenKind::LeftBracket, "'[' after array");
        if (current().kind != TokenKind::RightBracket) append(*node, expression());
        else if (!parameter) fail("array size is required outside a parameter type");
        expect(TokenKind::RightBracket, "']' after array size");
        append(*node, type(parameter));
    } else {
        if (!is_type_name(current().kind)) fail("expected a scalar or void function return type");
        const Token result = take();
        append(*node, std::make_unique<Node>(NodeKind::Type, result.span, result.lexeme));
        expect(TokenKind::LeftParen, "'(' before parameters");
        if (current().kind != TokenKind::RightParen) {
            do {
                const Token name = expect(TokenKind::Identifier, "parameter name");
                auto param = std::make_unique<Node>(NodeKind::Param, name.span);
                append(*param, std::make_unique<Node>(NodeKind::Identifier, name.span, name.lexeme));
                expect(TokenKind::Colon, "':' after parameter name");
                append(*param, type(true));
                param->span.end = param->children.back()->span.end;
                append(*node, std::move(param));
            } while (match(TokenKind::Comma));
        }
        expect(TokenKind::RightParen, "')' after parameters");
    }
    node->span.end = tokens_[next_ - 1].span.end;
    return node;
}

NodePtr Parser::declaration(bool global) {
    const Token name = expect(TokenKind::Identifier, "declaration name");
    expect(TokenKind::Colon, "':' after declaration name");
    auto declared_type = type();
    const bool function = declared_type->text == "function";
    auto node = std::make_unique<Node>(function ? NodeKind::FuncDecl : NodeKind::VarDecl, name.span);
    append(*node, std::make_unique<Node>(NodeKind::Identifier, name.span, name.lexeme));
    append(*node, std::move(declared_type));
    if (function) {
        if (match(TokenKind::Assign)) {
            if (!global) fail("function definitions cannot be nested");
            append(*node, block());
        } else {
            expect(TokenKind::Semicolon, "';' after function prototype");
        }
    } else {
        if (match(TokenKind::Assign)) append(*node, initializer());
        expect(TokenKind::Semicolon, "';' after declaration");
    }
    node->span.end = function && node->children.size() == 3
        ? node->children[2]->span.end : tokens_[next_ - 1].span.end;
    return node;
}

NodePtr Parser::initializer() {
    DepthGuard guard(*this);
    if (current().kind != TokenKind::LeftBrace) return expression();
    auto node = std::make_unique<Node>(NodeKind::InitList, take().span);
    if (current().kind != TokenKind::RightBrace) {
        do { append(*node, initializer()); } while (match(TokenKind::Comma));
    }
    node->span.end = expect(TokenKind::RightBrace, "'}' after initializer list").span.end;
    return node;
}

NodePtr Parser::block() {
    DepthGuard guard(*this);
    auto node = std::make_unique<Node>(NodeKind::BlockStmt,
                                     expect(TokenKind::LeftBrace, "'{' before block").span);
    while (current().kind != TokenKind::RightBrace && current().kind != TokenKind::End) {
        const auto start = next_;
        try {
            append(*node, statement());
        } catch (const ParseError&) {
            synchronize(true, start);
        }
    }
    if (current().kind == TokenKind::End) {
        diagnostics_.push_back({current().span, "parser", "expected '}' after block, found End"});
        node->span.end = current().span.end;
        node->open_ended = true;
    } else {
        node->span.end = take().span.end;
    }
    return node;
}

NodePtr Parser::optional_expression(TokenKind stop) {
    if (current().kind == stop) return std::make_unique<Node>(NodeKind::EmptyStmt, current().span);
    return expression();
}

NodePtr Parser::statement(bool stop_at_else) {
    DepthGuard guard(*this);
    const auto statement_start = next_;
    const Token start = current();
    if (start.kind == TokenKind::Identifier && current(1).kind == TokenKind::Colon)
        return declaration(false);
    if (start.kind == TokenKind::LeftBrace) return block();
    if (match(TokenKind::Semicolon)) return std::make_unique<Node>(NodeKind::EmptyStmt, start.span);
    NodePtr node;
    if (match(TokenKind::KwIf)) {
        node = std::make_unique<Node>(NodeKind::IfStmt, start.span);
        const auto opening = next_;
        try {
            expect(TokenKind::LeftParen, "'(' after if");
            append(*node, expression());
            expect(TokenKind::RightParen, "')' after condition");
        } catch (const ParseError&) {
            if (recover_header(opening)) controlled_body(true);
            if (match(TokenKind::KwElse)) controlled_body(stop_at_else);
            return error_statement(statement_start, "if");
        }
        append(*node, controlled_body(true));
        if (match(TokenKind::KwElse)) append(*node, controlled_body(stop_at_else));
    } else if (match(TokenKind::KwFor)) {
        node = std::make_unique<Node>(NodeKind::ForStmt, start.span);
        const auto opening = next_;
        try {
            expect(TokenKind::LeftParen, "'(' after for");
            append(*node, optional_expression(TokenKind::Semicolon));
            expect(TokenKind::Semicolon, "';' after for initializer");
            append(*node, optional_expression(TokenKind::Semicolon));
            expect(TokenKind::Semicolon, "';' after for condition");
            append(*node, optional_expression(TokenKind::RightParen));
            expect(TokenKind::RightParen, "')' after for step");
        } catch (const ParseError&) {
            const bool body = recover_header(opening);
            if (body && current().kind != TokenKind::RightBrace &&
                current().kind != TokenKind::KwElse && current().kind != TokenKind::End) {
                controlled_body(stop_at_else);
            }
            return error_statement(statement_start, "for");
        }
        append(*node, controlled_body(stop_at_else));
    } else if (match(TokenKind::KwReturn)) {
        node = std::make_unique<Node>(NodeKind::ReturnStmt, start.span);
        if (current().kind != TokenKind::Semicolon) append(*node, expression());
        expect(TokenKind::Semicolon, "';' after return");
    } else if (match(TokenKind::KwPrint)) {
        node = std::make_unique<Node>(NodeKind::PrintStmt, start.span);
        if (current().kind != TokenKind::Semicolon) {
            do { append(*node, expression()); } while (match(TokenKind::Comma));
        }
        expect(TokenKind::Semicolon, "';' after print");
    } else {
        if (start.kind == TokenKind::KwWhile) fail("while is reserved; use a for statement in baseline B-Minor");
        node = std::make_unique<Node>(NodeKind::ExprStmt, start.span);
        append(*node, expression());
        expect(TokenKind::Semicolon, "';' after expression");
    }
    node->span.end = tokens_[next_ - 1].span.end;
    if (!node->children.empty() && node->children.back()->span.end.offset > node->span.end.offset)
        node->span.end = node->children.back()->span.end;
    return node;
}

ParseResult Parser::parse_expression() {
    NodePtr root;
    try {
        root = expression();
        expect(TokenKind::End, "end of expression");
    } catch (const ParseError&) {
        root.reset();
    }
    return {std::move(root), std::move(diagnostics_)};
}

NodePtr Parser::join(NodeKind kind, const Token& op, NodePtr left, NodePtr right) {
    auto node = std::make_unique<Node>(kind, Span{left->span.begin, right->span.end}, op.lexeme);
    append(*node, std::move(left));
    append(*node, std::move(right));
    return node;
}

NodePtr Parser::expression() { return assignment(); }

NodePtr Parser::assignment() {
    DepthGuard guard(*this);
    auto left = logical_or();
    if (current().kind != TokenKind::Assign) return left;
    const Token op = take();
    auto right = assignment();
    return join(NodeKind::AssignExpr, op, std::move(left), std::move(right));
}

NodePtr Parser::binary(NodePtr (Parser::*operand)(), std::initializer_list<TokenKind> operators) {
    auto left = (this->*operand)();
    std::size_t count = 0;
    while (std::find(operators.begin(), operators.end(), current().kind) != operators.end()) {
        if (++count > depth_limit) fail("operator chain limit exceeded");
        const Token op = take();
        auto right = (this->*operand)();
        left = join(NodeKind::BinaryExpr, op, std::move(left), std::move(right));
    }
    return left;
}

NodePtr Parser::logical_or() { return binary(&Parser::logical_and, {TokenKind::OrOr}); }
NodePtr Parser::logical_and() { return binary(&Parser::comparison, {TokenKind::AndAnd}); }
NodePtr Parser::comparison() {
    return binary(&Parser::additive, {TokenKind::Less, TokenKind::LessEqual,
        TokenKind::Greater, TokenKind::GreaterEqual, TokenKind::EqualEqual, TokenKind::BangEqual});
}
NodePtr Parser::additive() { return binary(&Parser::multiplicative, {TokenKind::Plus, TokenKind::Minus}); }
NodePtr Parser::multiplicative() {
    return binary(&Parser::power, {TokenKind::Star, TokenKind::Slash, TokenKind::Percent});
}

NodePtr Parser::power() {
    DepthGuard guard(*this);
    auto left = unary();
    if (current().kind != TokenKind::Caret) return left;
    const Token op = take();
    auto right = power();
    return join(NodeKind::BinaryExpr, op, std::move(left), std::move(right));
}

NodePtr Parser::unary() {
    DepthGuard guard(*this);
    if (current().kind != TokenKind::Minus && current().kind != TokenKind::Bang) return postfix();
    const Token op = take();
    auto value = unary();
    auto node = std::make_unique<Node>(NodeKind::UnaryExpr, Span{op.span.begin, value->span.end}, op.lexeme);
    append(*node, std::move(value));
    return node;
}

NodePtr Parser::postfix() {
    auto value = access();
    std::size_t count = 0;
    while (current().kind == TokenKind::PlusPlus || current().kind == TokenKind::MinusMinus) {
        if (++count > depth_limit) fail("postfix chain limit exceeded");
        const Token op = take();
        auto node = std::make_unique<Node>(NodeKind::PostfixExpr, Span{value->span.begin, op.span.end}, op.lexeme);
        append(*node, std::move(value));
        value = std::move(node);
    }
    return value;
}

NodePtr Parser::access() {
    auto value = primary();
    std::size_t count = 0;
    while (current().kind == TokenKind::LeftParen || current().kind == TokenKind::LeftBracket) {
        if (++count > depth_limit) fail("access chain limit exceeded");
        const Token open = take();
        const bool call = open.kind == TokenKind::LeftParen;
        auto node = std::make_unique<Node>(call ? NodeKind::CallExpr : NodeKind::IndexExpr, value->span);
        append(*node, std::move(value));
        if (call) {
            if (current().kind != TokenKind::RightParen) {
                do { append(*node, expression()); } while (match(TokenKind::Comma));
            }
            node->span.end = expect(TokenKind::RightParen, "')' after arguments").span.end;
        } else {
            append(*node, expression());
            node->span.end = expect(TokenKind::RightBracket, "']' after index").span.end;
        }
        value = std::move(node);
    }
    return value;
}

NodePtr Parser::primary() {
    const Token token = current();
    NodeKind kind;
    switch (token.kind) {
    case TokenKind::Identifier: kind = NodeKind::Identifier; break;
    case TokenKind::Integer: kind = NodeKind::IntegerLiteral; break;
    case TokenKind::Boolean: kind = NodeKind::BooleanLiteral; break;
    case TokenKind::String: kind = NodeKind::StringLiteral; break;
    case TokenKind::Character: kind = NodeKind::CharLiteral; break;
    case TokenKind::LeftParen: {
        take();
        auto node = std::make_unique<Node>(NodeKind::GroupExpr, token.span);
        append(*node, expression());
        node->span.end = expect(TokenKind::RightParen, "')' after expression").span.end;
        return node;
    }
    default: fail("expected an expression, found " + std::string(token_name(token.kind)));
    }
    take();
    return std::make_unique<Node>(kind, token.span, token.lexeme);
}

} // namespace bminor
