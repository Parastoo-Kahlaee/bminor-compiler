#include "bminor/editor.hpp"

#include <algorithm>
#include <stdexcept>
#include <tuple>

namespace bminor {
namespace {
bool identifier_byte(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_';
}

bool unclosed_literal(const Token& token) {
    if (token.kind != TokenKind::Invalid || token.lexeme.empty() ||
        (token.lexeme.front() != '"' && token.lexeme.front() != '\'')) return false;
    const auto quote = token.lexeme.front();
    for (std::size_t i = 1; i < token.lexeme.size(); ++i) {
        if (token.lexeme[i] == '\\') ++i;
        else if (token.lexeme[i] == quote) return false;
    }
    return true;
}

struct Frame {
    TokenKind opening;
    const Token* callee = nullptr;
    std::size_t argument = 0;
};

// Token context supplements the recovered AST when the parser discarded an
// unfinished expression. Names and types always come from semantic queries.
TypePtr expected_argument(const std::vector<const Token*>& before,
                          const ResolutionResult& resolution, const TypeCheckResult& types) {
    std::vector<Frame> stack;
    for (std::size_t i = 0; i < before.size(); ++i) {
        const auto kind = before[i]->kind;
        if (kind == TokenKind::LeftParen || kind == TokenKind::LeftBracket || kind == TokenKind::LeftBrace) {
            const Token* callee = kind == TokenKind::LeftParen && i &&
                before[i - 1]->kind == TokenKind::Identifier ? before[i - 1] : nullptr;
            stack.push_back({kind, callee, 0});
        } else if (kind == TokenKind::Comma && !stack.empty()) {
            ++stack.back().argument;
        } else if (kind == TokenKind::RightParen || kind == TokenKind::RightBracket || kind == TokenKind::RightBrace) {
            const auto opening = kind == TokenKind::RightParen ? TokenKind::LeftParen :
                kind == TokenKind::RightBracket ? TokenKind::LeftBracket : TokenKind::LeftBrace;
            // Recovery may skip an unfinished call/index before a closing
            // delimiter. Discard those frames, but never cross a block boundary
            // searching for a ')' or ']'.
            while (!stack.empty() && stack.back().opening != opening &&
                   stack.back().opening != TokenKind::LeftBrace) stack.pop_back();
            if (!stack.empty() && stack.back().opening == opening) stack.pop_back();
        } else if (kind == TokenKind::Semicolon) {
            // Do not carry an unfinished call across an independent statement.
            while (!stack.empty() && stack.back().opening != TokenKind::LeftBrace) stack.pop_back();
        }
    }
    // Only the current argument's direct expression is ranked. A nested call
    // supplies its own expected type; array indices/group subexpressions do not.
    if (stack.empty() || !stack.back().callee) return {};
    const auto& call = stack.back();
    const auto scope = resolution.table.scope_at(call.callee->span.begin);
    if (!scope) return {};
    const auto id = resolution.table.lookup(*scope, call.callee->lexeme, call.callee->span.begin);
    if (!id) return {};
    const auto type = types.type_at(resolution.table, *id, call.callee->span.begin);
    if (!type || type->kind != TypeKind::Function || call.argument >= type->parameters.size()) return {};
    return type->parameters[call.argument];
}

bool array_element_position(const std::vector<const Token*>& before) {
    if (before.empty() || before.back()->kind != TokenKind::RightBracket) return false;
    std::size_t nesting = 0;
    for (std::size_t i = before.size(); i-- > 0;) {
        if (before[i]->kind == TokenKind::RightBracket) ++nesting;
        else if (before[i]->kind == TokenKind::LeftBracket && --nesting == 0)
            return i && before[i - 1]->kind == TokenKind::KwArray;
    }
    return false;
}
}

Location cursor_location(const SourceFile& source, std::size_t line, std::size_t column) {
    if (!line || !column) throw std::invalid_argument("cursor line and column must be positive");
    Location at{source.name, 1, 1, 0};
    while (true) {
        if (at.line == line && at.column == column) return at;
        if (at.offset == source.text.size()) break;
        const auto c = source.text[at.offset++];
        if (c == '\r' || c == '\n') {
            if (c == '\r' && at.offset < source.text.size() && source.text[at.offset] == '\n') ++at.offset;
            ++at.line;
            at.column = 1;
        } else ++at.column;
    }
    throw std::invalid_argument("cursor position is outside the source");
}

CompletionResult complete(const SourceFile& source, const std::vector<Token>& tokens,
                          const ResolutionResult& resolution, const TypeCheckResult& types,
                          const Location& requested) {
    const auto cursor = cursor_location(source, requested.line, requested.column);
    CompletionResult result;
    result.context = "expression";
    auto start = cursor.offset;
    while (start && identifier_byte(static_cast<unsigned char>(source.text[start - 1]))) --start;
    auto end = cursor.offset;
    while (end < source.text.size() && identifier_byte(static_cast<unsigned char>(source.text[end]))) ++end;
    result.prefix = source.text.substr(start, cursor.offset - start);
    auto begin = cursor;
    begin.column -= cursor.offset - start;
    begin.offset = start;
    auto finish = cursor;
    finish.column += end - cursor.offset;
    finish.offset = end;
    result.replacement = {begin, finish};

    std::vector<const Token*> before;
    for (const auto& token : tokens) {
        const bool invalid_literal = token.kind == TokenKind::Invalid && !token.lexeme.empty() &&
            (token.lexeme.front() == '"' || token.lexeme.front() == '\'');
        const bool literal = token.kind == TokenKind::String || token.kind == TokenKind::Character || invalid_literal;
        const bool unfinished_comment = token.kind == TokenKind::Invalid && token.lexeme.compare(0, 2, "/*") == 0;
        const bool comment = token.kind == TokenKind::LineComment || token.kind == TokenKind::BlockComment || unfinished_comment;
        const bool open_at_end = token.kind == TokenKind::LineComment || unfinished_comment || unclosed_literal(token);
        if ((literal || comment) && token.span.begin.offset <= cursor.offset &&
            (cursor.offset < token.span.end.offset ||
             (open_at_end && cursor.offset == token.span.end.offset))) {
            result.context = "none";
            return result;
        }
        if (token.span.end.offset <= start && !is_trivia(token.kind) && token.kind != TokenKind::End)
            before.push_back(&token);
    }
    const auto previous = before.empty() ? TokenKind::End : before.back()->kind;
    const bool return_type = previous == TokenKind::KwFunction;
    const bool type_position = previous == TokenKind::Colon || return_type || array_element_position(before);
    if (type_position) {
        result.context = "type";
        std::vector<std::string> names{"boolean", "char", "integer", "string"};
        if (return_type) names.push_back("void");
        else { names.push_back("array"); names.push_back("function"); }
        std::sort(names.begin(), names.end());
        for (const auto& name : names) if (name.compare(0, result.prefix.size(), result.prefix) == 0)
            result.items.push_back({name, "type", name, std::nullopt, false, 0});
        return result;
    }

    result.expected_type = expected_argument(before, resolution, types);
    if (result.expected_type) result.context = "argument";
    const auto current_scope = resolution.table.scope_at(cursor);
    for (auto id : resolution.table.visible_symbols(cursor)) {
        const auto& symbol = resolution.table.symbol(id);
        if (symbol.name.compare(0, result.prefix.size(), result.prefix) != 0) continue;
        const auto type = types.type_at(resolution.table, id, cursor);
        std::size_t distance = 0;
        for (auto scope = current_scope; scope && *scope != symbol.scope;
             scope = resolution.table.scope(*scope).parent) ++distance;
        const bool match = result.expected_type && !contains_error(result.expected_type) &&
            type && !contains_error(type) && accepts(result.expected_type, type);
        result.items.push_back({symbol.name, std::string(symbol_kind_name(symbol.kind)),
                                to_string(type), id, match, distance});
    }
    std::sort(result.items.begin(), result.items.end(), [&](const Completion& a, const Completion& b) {
        return std::make_tuple(!a.matches_expected, a.name != result.prefix, a.scope_distance, a.name) <
               std::make_tuple(!b.matches_expected, b.name != result.prefix, b.scope_distance, b.name);
    });
    return result;
}

std::optional<Hover> hover(const ResolutionResult& resolution, const TypeCheckResult& types,
                           const Location& cursor) {
    const auto id = resolution.symbol_at(cursor);
    if (!id) return std::nullopt;
    const auto& symbol = resolution.table.symbol(*id);
    const Declaration* declaration = resolution.table.declaration_at(*id, cursor);
    // A declaration name can precede its visibility point. Select that exact
    // accepted declaration rather than a later prototype or the first signature.
    for (const auto& candidate : symbol.declarations)
        if (contains(candidate.name_span, cursor)) declaration = &candidate;
    if (!declaration) return std::nullopt;
    const auto found = types.declaration_types.find(declaration->syntax);
    const auto type = found == types.declaration_types.end() ? TypePtr{} : found->second;
    const auto spelling = type ? to_string(type) : declaration->type.spelling;
    return Hover{*id, symbol.name, std::string(symbol_kind_name(symbol.kind)), spelling,
                 type && type->kind == TypeKind::Function ? std::optional<std::string>(spelling) : std::nullopt,
                 declaration->name_span.begin};
}
} // namespace bminor
