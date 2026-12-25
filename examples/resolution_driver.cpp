#include "bminor/lexer.hpp"
#include "bminor/parser.hpp"
#include "bminor/resolver.hpp"

#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

using namespace bminor;

namespace {
std::size_t coordinate(const char* argument) {
    const std::string text = argument;
    if (text.empty() || text.find_first_not_of("0123456789") != std::string::npos)
        throw std::invalid_argument("positions must be positive integers");
    std::size_t consumed = 0;
    const auto value = std::stoull(text, &consumed);
    if (!value || consumed != text.size() || value > static_cast<std::size_t>(-1))
        throw std::invalid_argument("position out of range");
    return static_cast<std::size_t>(value);
}
void print_symbol(const Symbol& symbol) {
    std::cout << "symbol " << symbol.id << ' ' << symbol.name << ' ' << symbol_kind_name(symbol.kind)
              << " scope=" << symbol.scope << " type=" << symbol.type.spelling
              << " declared=" << symbol.definition_loc.line << ':' << symbol.definition_loc.column
              << " declarations=" << symbol.declarations.size()
              << " initialized=" << symbol.is_initialized << " used=" << symbol.is_used << '\n';
    for (const auto& reference : symbol.references) {
        const char* access = reference.access == AccessKind::Read ? "read" :
                             reference.access == AccessKind::Write ? "write" : "read-write";
        std::cout << "  reference " << reference.span.begin.line << ':' << reference.span.begin.column
                  << ' ' << access << '\n';
    }
}
}

int main(int argc, char** argv) {
    try {
        if (argc != 2 && argc != 4) {
            std::cerr << "Usage: resolve-example SOURCE [LINE COLUMN]\n";
            return 2;
        }
        std::ifstream input(argv[1], std::ios::binary);
        if (!input) throw std::runtime_error("cannot open source file");
        SourceFile source{argv[1], std::string(std::istreambuf_iterator<char>(input), {})};
        if (input.bad()) throw std::runtime_error("cannot read source file");
        const auto lexed = Lexer(source).scan();
        const auto parsed = Parser(lexed.tokens).parse();
        const auto resolved = resolve(*parsed.root);
        for (const auto& diagnostic : lexed.diagnostics) std::cerr << describe(diagnostic) << '\n';
        for (const auto& diagnostic : parsed.diagnostics) std::cerr << describe(diagnostic) << '\n';
        for (const auto& diagnostic : resolved.diagnostics) {
            const auto& at = diagnostic.span.begin;
            std::cerr << at.file << ':' << at.line << ':' << at.column << ": "
                      << resolution_severity_name(diagnostic.severity) << " ["
                      << resolution_code_name(diagnostic.code) << "]: " << diagnostic.message << '\n';
        }
        for (const auto& scope : resolved.table.scopes()) {
            std::cout << "scope " << scope.id << ' ' << scope_kind_name(scope.kind) << " parent=";
            if (scope.parent) std::cout << *scope.parent;
            else std::cout << "none";
            std::cout << '\n';
        }
        for (const auto& symbol : resolved.table.symbols()) print_symbol(symbol);
        if (argc == 4) {
            const Location cursor{source.name, coordinate(argv[2]), coordinate(argv[3]), 0};
            const auto scope = resolved.table.scope_at(cursor);
            if (!scope) throw std::invalid_argument("position is outside the retained source span");
            std::cout << "visible:";
            for (auto id : resolved.table.visible_symbols(cursor)) std::cout << ' ' << resolved.table.symbol(id).name;
            std::cout << '\n';
            if (const auto symbol = resolved.symbol_at(cursor)) {
                std::cout << "at-position: ";
                print_symbol(resolved.table.symbol(*symbol));
            } else std::cout << "at-position: none\n";
        }
        return resolved.has_errors() || !lexed.diagnostics.empty() || !parsed.diagnostics.empty() ? 1 : 0;
    } catch (const std::exception& error) {
        std::cerr << "resolve-example: " << error.what() << '\n';
        return 2;
    }
}
