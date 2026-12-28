#pragma once

#include "bminor/token.hpp"
#include "bminor/type_checker.hpp"

namespace bminor {

struct Completion {
    std::string name;
    std::string kind;
    std::string type;
    std::optional<SymbolId> symbol;
    bool matches_expected = false;
    std::size_t scope_distance = 0;
};

struct CompletionResult {
    std::string context;
    std::string prefix;
    Span replacement;
    TypePtr expected_type;
    std::vector<Completion> items;
};

struct Hover {
    SymbolId symbol;
    std::string name;
    std::string kind;
    std::string type;
    std::optional<std::string> signature;
    Location declaration;
};

// Validates one-based byte coordinates, including the insertion position at EOF.
// CRLF is one newline; tabs are one byte column. Throws invalid_argument.
Location cursor_location(const SourceFile& source, std::size_t line, std::size_t column);
CompletionResult complete(const SourceFile& source, const std::vector<Token>& tokens,
                          const ResolutionResult& resolution, const TypeCheckResult& types,
                          const Location& cursor);
std::optional<Hover> hover(const ResolutionResult& resolution, const TypeCheckResult& types,
                           const Location& cursor);

} // namespace bminor
