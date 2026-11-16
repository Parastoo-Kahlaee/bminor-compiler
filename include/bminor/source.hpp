#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace bminor {

struct SourceFile {
    std::string name;
    std::string text;
};

struct Location {
    std::string file;
    std::size_t line = 1;
    std::size_t column = 1;
    std::size_t offset = 0;
};

struct Span {
    Location begin;
    Location end;
};

struct Diagnostic {
    Span span;
    std::string stage;
    std::string message;
};

std::string quoted(std::string_view text);
std::string describe(const Diagnostic& diagnostic);

} // namespace bminor
