// Demonstration driver for type checking and initialization analysis. The final
// command-line interface and serialized output belong to Person 3.
#include "bminor/initialization.hpp"
#include "bminor/lexer.hpp"
#include "bminor/parser.hpp"
#include "bminor/type_checker.hpp"

#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

using namespace bminor;

namespace {
void print(const Span& span, std::string_view severity, std::string_view code, const std::string& message) {
    std::cerr << span.begin.file << ':' << span.begin.line << ':' << span.begin.column << ": "
              << severity << " [" << code << "]: " << message
              << " (length " << span.end.offset - span.begin.offset << ")\n";
}
}

int main(int argc, char** argv) {
    try {
        const bool dump = argc == 3 && std::string(argv[1]) == "--ast";
        if (argc != 2 && !dump) {
            std::cerr << "Usage: semantic-example [--ast] SOURCE\n";
            return 2;
        }
        const std::string path = argv[argc - 1];
        std::ifstream input(path, std::ios::binary);
        if (!input) throw std::runtime_error("cannot open source file");
        SourceFile source{path, std::string(std::istreambuf_iterator<char>(input), {})};
        const auto lexed = Lexer(source).scan();
        auto parsed = Parser(lexed.tokens).parse();
        const auto resolved = resolve(*parsed.root);
        auto types = check_types(*parsed.root, resolved);
        auto semantic = types.diagnostics;
        const auto warnings = check_initialization(*parsed.root, resolved);
        semantic.insert(semantic.end(), warnings.begin(), warnings.end());
        sort_diagnostics(semantic);

        for (const auto& diagnostic : lexed.diagnostics) std::cerr << describe(diagnostic) << '\n';
        for (const auto& diagnostic : parsed.diagnostics) std::cerr << describe(diagnostic) << '\n';
        for (const auto& d : resolved.diagnostics)
            print(d.span, resolution_severity_name(d.severity), resolution_code_name(d.code), d.message);
        for (const auto& d : semantic)
            print(d.span, resolution_severity_name(d.severity), semantic_code_name(d.code), d.message);
        if (dump) dump_ast(*parsed.root, std::cout);

        const bool failed = !lexed.diagnostics.empty() || !parsed.diagnostics.empty() ||
                            resolved.has_errors() || has_errors(semantic);
        return failed ? 1 : 0;
    } catch (const std::exception& error) {
        std::cerr << "semantic-example: " << error.what() << '\n';
        return 2;
    }
}
