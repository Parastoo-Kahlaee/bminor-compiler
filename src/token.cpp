#include "bminor/token.hpp"

namespace bminor {

std::string_view token_name(TokenKind kind) {
    switch (kind) {
#define TOKEN_NAME(value) case TokenKind::value: return #value
        TOKEN_NAME(Identifier); TOKEN_NAME(Integer); TOKEN_NAME(Boolean);
        TOKEN_NAME(String); TOKEN_NAME(Character);
        TOKEN_NAME(KwArray); TOKEN_NAME(KwBoolean); TOKEN_NAME(KwChar);
        TOKEN_NAME(KwElse); TOKEN_NAME(KwFor); TOKEN_NAME(KwFunction);
        TOKEN_NAME(KwIf); TOKEN_NAME(KwInteger); TOKEN_NAME(KwPrint);
        TOKEN_NAME(KwReturn); TOKEN_NAME(KwString); TOKEN_NAME(KwVoid);
        TOKEN_NAME(KwWhile);
        TOKEN_NAME(Plus); TOKEN_NAME(Minus); TOKEN_NAME(Star);
        TOKEN_NAME(Slash); TOKEN_NAME(Percent); TOKEN_NAME(Caret);
        TOKEN_NAME(Bang); TOKEN_NAME(PlusPlus); TOKEN_NAME(MinusMinus);
        TOKEN_NAME(Less); TOKEN_NAME(LessEqual); TOKEN_NAME(Greater);
        TOKEN_NAME(GreaterEqual); TOKEN_NAME(EqualEqual); TOKEN_NAME(BangEqual);
        TOKEN_NAME(AndAnd); TOKEN_NAME(OrOr); TOKEN_NAME(Assign);
        TOKEN_NAME(LeftParen); TOKEN_NAME(RightParen); TOKEN_NAME(LeftBrace);
        TOKEN_NAME(RightBrace); TOKEN_NAME(LeftBracket); TOKEN_NAME(RightBracket);
        TOKEN_NAME(Semicolon); TOKEN_NAME(Comma); TOKEN_NAME(Colon);
        TOKEN_NAME(Whitespace); TOKEN_NAME(LineComment); TOKEN_NAME(BlockComment);
        TOKEN_NAME(Invalid); TOKEN_NAME(End);
#undef TOKEN_NAME
    }
    return "Unknown";
}

bool is_trivia(TokenKind kind) {
    return kind == TokenKind::Whitespace || kind == TokenKind::LineComment ||
           kind == TokenKind::BlockComment;
}

bool is_keyword(TokenKind kind) {
    return kind >= TokenKind::KwArray && kind <= TokenKind::KwWhile;
}

bool is_type_name(TokenKind kind) {
    return kind == TokenKind::KwBoolean || kind == TokenKind::KwChar ||
           kind == TokenKind::KwInteger || kind == TokenKind::KwString ||
           kind == TokenKind::KwVoid;
}

bool is_operator(TokenKind kind) {
    return kind >= TokenKind::Plus && kind <= TokenKind::Assign;
}

} // namespace bminor
