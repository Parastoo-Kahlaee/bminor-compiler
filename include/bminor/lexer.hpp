#pragma once

#include "bminor/token.hpp"

#include <vector>

namespace bminor {

struct LexResult {
    std::vector<Token> tokens;
    std::vector<Diagnostic> diagnostics;
};

class Lexer {
public:
    explicit Lexer(const SourceFile& source);
    LexResult scan();

private:
    const SourceFile& source_;
    Location position_;
    LexResult result_;

    bool at_end() const;
    char peek(std::size_t distance = 0) const;
    char take();
    void emit(TokenKind kind, const Location& start);
    void invalid(const Location& start, const std::string& message);
    void word(const Location& start);
    void number(const Location& start);
    void literal(const Location& start);
    void symbol(const Location& start);
};

} // namespace bminor
