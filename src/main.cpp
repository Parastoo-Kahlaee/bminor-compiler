#include "bminor/lexer.hpp"

#include <fstream>
#include <iostream>
#include <iterator>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: bminor SOURCE\n";
        return 2;
    }
    std::ifstream input(argv[1], std::ios::binary);
    if (!input) {
        std::cerr << "Cannot open input: " << argv[1] << '\n';
        return 2;
    }
    bminor::SourceFile source{argv[1], std::string(std::istreambuf_iterator<char>(input), {})};
    auto result = bminor::Lexer(source).scan();
    for (const auto& token : result.tokens) {
        const auto& at = token.span.begin;
        std::cout << at.file << ':' << at.line << ':' << at.column << ' '
                  << bminor::token_name(token.kind) << ' '
                  << bminor::quoted(token.lexeme) << '\n';
    }
    for (const auto& error : result.diagnostics) std::cerr << bminor::describe(error) << '\n';
    return result.diagnostics.empty() ? 0 : 1;
}
