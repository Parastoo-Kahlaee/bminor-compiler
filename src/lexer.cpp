#include "bminor/lexer.hpp"

#include <string_view>
#include <unordered_map>
#include <utility>

namespace bminor {
namespace {

bool letter(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

bool digit(char c) { return c >= '0' && c <= '9'; }

bool space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

const std::unordered_map<std::string, TokenKind> keywords = {
    {"array", TokenKind::KwArray}, {"boolean", TokenKind::KwBoolean},
    {"char", TokenKind::KwChar}, {"else", TokenKind::KwElse},
    {"for", TokenKind::KwFor}, {"function", TokenKind::KwFunction},
    {"if", TokenKind::KwIf}, {"integer", TokenKind::KwInteger},
    {"print", TokenKind::KwPrint}, {"return", TokenKind::KwReturn},
    {"string", TokenKind::KwString}, {"void", TokenKind::KwVoid},
    {"while", TokenKind::KwWhile},
    {"true", TokenKind::Boolean}, {"false", TokenKind::Boolean}
};

} // namespace

Lexer::Lexer(const SourceFile& source) : source_(source) {
    position_.file = source.name;
}

bool Lexer::at_end() const { return position_.offset == source_.text.size(); }

char Lexer::peek(std::size_t distance) const {
    const auto offset = position_.offset + distance;
    return offset < source_.text.size() ? source_.text[offset] : '\0';
}

char Lexer::take() {
    const auto offset = position_.offset++;
    const char c = source_.text[offset];
    if (c == '\r') {
        ++position_.line;
        position_.column = 1;
    } else if (c == '\n') {
        if (offset == 0 || source_.text[offset - 1] != '\r') ++position_.line;
        position_.column = 1;
    } else {
        ++position_.column;
    }
    return c;
}

void Lexer::emit(TokenKind kind, const Location& start) {
    result_.tokens.push_back({kind,
        source_.text.substr(start.offset, position_.offset - start.offset),
        {start, position_}});
}

void Lexer::invalid(const Location& start, const std::string& message) {
    emit(TokenKind::Invalid, start);
    result_.diagnostics.push_back({{start, position_}, "lexer", message});
}

void Lexer::word(const Location& start) {
    while (!at_end() && (letter(peek()) || digit(peek()))) take();
    const auto text = source_.text.substr(start.offset, position_.offset - start.offset);
    if (text.size() > 256) {
        invalid(start, "identifier exceeds 256 characters");
        return;
    }
    const auto found = keywords.find(text);
    emit(found == keywords.end() ? TokenKind::Identifier : found->second, start);
}

void Lexer::number(const Location& start) {
    while (!at_end() && digit(peek())) take();
    emit(TokenKind::Integer, start);
}

void Lexer::symbol(const Location& start) {
    if (peek() == '/' && peek(1) == '/') {
        take(); take();
        while (!at_end() && peek() != '\r' && peek() != '\n') take();
        emit(TokenKind::LineComment, start);
        return;
    }
    if (peek() == '/' && peek(1) == '*') {
        take(); take();
        while (!at_end() && !(peek() == '*' && peek(1) == '/')) take();
        if (at_end()) {
            invalid(start, "unterminated block comment");
        } else {
            take(); take();
            emit(TokenKind::BlockComment, start);
        }
        return;
    }

    static const std::pair<std::string_view, TokenKind> symbols[] = {
        {"++", TokenKind::PlusPlus}, {"--", TokenKind::MinusMinus},
        {"<=", TokenKind::LessEqual}, {">=", TokenKind::GreaterEqual},
        {"==", TokenKind::EqualEqual}, {"!=", TokenKind::BangEqual},
        {"&&", TokenKind::AndAnd}, {"||", TokenKind::OrOr},
        {"+", TokenKind::Plus}, {"-", TokenKind::Minus}, {"*", TokenKind::Star},
        {"/", TokenKind::Slash}, {"%", TokenKind::Percent}, {"^", TokenKind::Caret},
        {"!", TokenKind::Bang}, {"<", TokenKind::Less}, {">", TokenKind::Greater},
        {"=", TokenKind::Assign}, {"(", TokenKind::LeftParen},
        {")", TokenKind::RightParen}, {"{", TokenKind::LeftBrace},
        {"}", TokenKind::RightBrace}, {"[", TokenKind::LeftBracket},
        {"]", TokenKind::RightBracket}, {";", TokenKind::Semicolon},
        {",", TokenKind::Comma}, {":", TokenKind::Colon}
    };
    for (const auto& entry : symbols) {
        if (source_.text.compare(position_.offset, entry.first.size(), entry.first) == 0) {
            for (std::size_t i = 0; i < entry.first.size(); ++i) take();
            emit(entry.second, start);
            return;
        }
    }
    take();
    invalid(start, "unrecognized character");
}

LexResult Lexer::scan() {
    while (!at_end()) {
        const Location start = position_;
        if (space(peek())) {
            while (!at_end() && space(peek())) take();
            emit(TokenKind::Whitespace, start);
        } else if (letter(peek())) {
            word(start);
        } else if (digit(peek())) {
            number(start);
        } else {
            symbol(start);
        }
    }
    emit(TokenKind::End, position_);
    return std::move(result_);
}

} // namespace bminor
