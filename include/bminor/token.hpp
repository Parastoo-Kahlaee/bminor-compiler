#pragma once

#include "bminor/source.hpp"

namespace bminor {

enum class TokenKind {
    Identifier, Integer, Boolean, String, Character,
    KwArray, KwBoolean, KwChar, KwElse, KwFor, KwFunction, KwIf,
    KwInteger, KwPrint, KwReturn, KwString, KwVoid, KwWhile,
    Plus, Minus, Star, Slash, Percent, Caret, Bang,
    PlusPlus, MinusMinus, Less, LessEqual, Greater, GreaterEqual,
    EqualEqual, BangEqual, AndAnd, OrOr, Assign,
    LeftParen, RightParen, LeftBrace, RightBrace, LeftBracket, RightBracket,
    Semicolon, Comma, Colon,
    Whitespace, LineComment, BlockComment, Invalid, End
};

struct Token {
    TokenKind kind;
    std::string lexeme;
    Span span;
};

std::string_view token_name(TokenKind kind);
bool is_trivia(TokenKind kind);
bool is_keyword(TokenKind kind);
bool is_type_name(TokenKind kind);
bool is_operator(TokenKind kind);

} // namespace bminor
