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
    node->children.push_back(std::move(left));
    node->children.push_back(std::move(right));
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
    node->children.push_back(std::move(value));
    return node;
}

NodePtr Parser::postfix() {
    auto value = access();
    std::size_t count = 0;
    while (current().kind == TokenKind::PlusPlus || current().kind == TokenKind::MinusMinus) {
        if (++count > depth_limit) fail("postfix chain limit exceeded");
        const Token op = take();
        auto node = std::make_unique<Node>(NodeKind::PostfixExpr, Span{value->span.begin, op.span.end}, op.lexeme);
        node->children.push_back(std::move(value));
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
        node->children.push_back(std::move(value));
        if (call) {
            if (current().kind != TokenKind::RightParen) {
                do { node->children.push_back(expression()); } while (match(TokenKind::Comma));
            }
            node->span.end = expect(TokenKind::RightParen, "')' after arguments").span.end;
        } else {
            node->children.push_back(expression());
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
        node->children.push_back(expression());
        node->span.end = expect(TokenKind::RightParen, "')' after expression").span.end;
        return node;
    }
    default: fail("expected an expression, found " + std::string(token_name(token.kind)));
    }
    take();
    return std::make_unique<Node>(kind, token.span, token.lexeme);
}

} // namespace bminor
