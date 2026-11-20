#pragma once

#include "bminor/ast.hpp"
#include "bminor/token.hpp"

#include <initializer_list>

namespace bminor {

struct ParseResult {
    NodePtr root;
    std::vector<Diagnostic> diagnostics;
};

class Parser {
public:
    explicit Parser(const std::vector<Token>& tokens);
    ParseResult parse();
    ParseResult parse_expression();

private:
    struct ParseError {};
    class DepthGuard {
    public:
        explicit DepthGuard(Parser& parser);
        ~DepthGuard();
    private:
        Parser& parser_;
    };

    static constexpr std::size_t depth_limit = 256;
    std::vector<Token> tokens_;
    std::vector<Diagnostic> diagnostics_;
    std::size_t next_ = 0;
    std::size_t depth_ = 0;

    const Token& current(std::size_t distance = 0) const;
    Token take();
    bool match(TokenKind kind);
    Token expect(TokenKind kind, const std::string& description);
    [[noreturn]] void fail(const std::string& message);
    void append(Node& parent, NodePtr child);
    void synchronize(bool in_block, std::size_t attempt_start, bool stop_at_else = false);
    bool recover_header(std::size_t opening);
    NodePtr error_statement(std::size_t start, const std::string& text = {});
    NodePtr controlled_body(bool stop_at_else);
    NodePtr declaration(bool global);
    NodePtr type(bool parameter = false);
    NodePtr initializer();
    NodePtr block();
    NodePtr statement(bool stop_at_else = false);
    NodePtr optional_expression(TokenKind stop);
    NodePtr expression();
    NodePtr assignment();
    NodePtr logical_or();
    NodePtr logical_and();
    NodePtr comparison();
    NodePtr additive();
    NodePtr multiplicative();
    NodePtr power();
    NodePtr unary();
    NodePtr postfix();
    NodePtr access();
    NodePtr primary();
    NodePtr binary(NodePtr (Parser::*operand)(), std::initializer_list<TokenKind> operators);
    NodePtr join(NodeKind kind, const Token& op, NodePtr left, NodePtr right);
};

} // namespace bminor
