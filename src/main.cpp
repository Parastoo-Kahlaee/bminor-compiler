#include "bminor/lexer.hpp"
#include "bminor/parser.hpp"
#include "bminor/render.hpp"
#include "bminor/editor_output.hpp"
#include "bminor/initialization.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <optional>
#include <sstream>
#include <stdexcept>

namespace {

using namespace bminor;

enum class Mode { Ansi, Html, Tokens, Ast, Check, SemanticCheck, Diagnostics, Complete, Hover };

struct Options {
    Mode mode = Mode::Ansi;
    std::string input;
    std::string output;
    bool help = false;
    std::size_t line = 0;
    std::size_t column = 0;
};

const char* usage =
    "Usage: bminor [MODE] [-o FILE] SOURCE\n"
    "\n"
    "  --format ansi|html  Highlight source (default: ansi)\n"
    "  --tokens            Dump all tokens, including comments and whitespace\n"
    "  --ast               Dump the complete or recovered syntax tree\n"
    "  --check             Report lexical and syntax errors without rendering\n"
    "  --semantic-check    Report errors, warnings and info from all stages\n"
    "  --diagnostics       Write all diagnostics as a JSON array\n"
    "  --complete LINE COL Write completion JSON at a one-based byte position\n"
    "  --hover LINE COL    Write exact-binding hover JSON (or null)\n"
    "  -o FILE             Write output to FILE instead of standard output\n"
    "  -h, --help          Show this help\n"
    "\n"
    "Use - for standard input/output, or -- before a filename beginning with -.\n"
    "Exit codes: 0 success, 1 source errors, 2 command or file errors.\n";

std::size_t coordinate(const std::string& text) {
    if (text.empty() || text.find_first_not_of("0123456789") != std::string::npos)
        throw std::runtime_error("cursor coordinates must be positive integers");
    const auto value = std::stoull(text);
    if (!value || value > std::numeric_limits<std::size_t>::max())
        throw std::runtime_error("cursor coordinate is out of range");
    return static_cast<std::size_t>(value);
}

Options options(int argc, char** argv) {
    Options result;
    std::optional<Mode> selected;
    bool positional = false;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (!positional && arg == "--") {
            positional = true;
        } else if (!positional && (arg == "--help" || arg == "-h")) {
            result.help = true;
        } else if (!positional && arg == "-o") {
            if (++i == argc) throw std::runtime_error("-o requires an output filename");
            if (!result.output.empty()) throw std::runtime_error("output filename specified twice");
            result.output = argv[i];
            if (result.output.empty()) throw std::runtime_error("output filename must not be empty");
        } else if (!positional && (arg == "--format" || arg == "--tokens" ||
                                   arg == "--ast" || arg == "--check" || arg == "--semantic-check" ||
                                   arg == "--diagnostics" || arg == "--complete" || arg == "--hover")) {
            if (selected) throw std::runtime_error("choose only one output mode");
            if (arg == "--tokens") selected = Mode::Tokens;
            else if (arg == "--ast") selected = Mode::Ast;
            else if (arg == "--check") selected = Mode::Check;
            else if (arg == "--semantic-check") selected = Mode::SemanticCheck;
            else if (arg == "--diagnostics") selected = Mode::Diagnostics;
            else if (arg == "--complete" || arg == "--hover") {
                selected = arg == "--complete" ? Mode::Complete : Mode::Hover;
                if (i + 2 >= argc) throw std::runtime_error(arg + " requires LINE COL");
                result.line = coordinate(argv[++i]);
                result.column = coordinate(argv[++i]);
            }
            else {
                if (++i == argc) throw std::runtime_error("--format requires ansi or html");
                const std::string format = argv[i];
                if (format == "ansi") selected = Mode::Ansi;
                else if (format == "html") selected = Mode::Html;
                else throw std::runtime_error("unknown format: " + format);
            }
        } else if (!positional && arg.size() > 1 && arg[0] == '-') {
            throw std::runtime_error("unknown option: " + arg);
        } else {
            if (arg.empty()) throw std::runtime_error("source filename must not be empty");
            if (!result.input.empty()) throw std::runtime_error("expected exactly one source filename");
            result.input = arg;
        }
    }
    if (selected) result.mode = *selected;
    if (!result.help && result.input.empty()) throw std::runtime_error("a source filename is required");
    if ((result.mode == Mode::Check || result.mode == Mode::SemanticCheck) && !result.output.empty())
        throw std::runtime_error("check modes do not produce an output file");
    return result;
}

SourceFile read_source(const std::string& path) {
    if (path == "-") {
        std::string text(std::istreambuf_iterator<char>(std::cin), {});
        if (std::cin.bad()) throw std::runtime_error("cannot read standard input");
        return {"<stdin>", std::move(text)};
    }
    if (!std::filesystem::is_regular_file(path))
        throw std::runtime_error("input is not a readable regular file: " + path);
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error("cannot open input: " + path);
    std::string text(std::istreambuf_iterator<char>(input), {});
    if (input.bad()) throw std::runtime_error("cannot read input: " + path);
    return {path, std::move(text)};
}

void write_output(const Options& opts, const std::string& text) {
    if (opts.output.empty() || opts.output == "-") {
        std::cout << text;
        std::cout.flush();
        if (!std::cout) throw std::runtime_error("cannot write standard output");
        return;
    }
    if (opts.input != "-") {
        std::error_code error;
        if (std::filesystem::equivalent(opts.input, opts.output, error))
            throw std::runtime_error("output must not overwrite the source file");
    }
    std::ofstream output(opts.output, std::ios::binary | std::ios::trunc);
    if (!output) throw std::runtime_error("cannot open output: " + opts.output);
    output << text;
    output.flush();
    if (!output) throw std::runtime_error("cannot write output: " + opts.output);
}

int run(const Options& opts) {
    const auto source = read_source(opts.input);
    const bool query = opts.mode == Mode::Complete || opts.mode == Mode::Hover;
    const auto cursor = query ? cursor_location(source, opts.line, opts.column) : Location{};
    auto lexed = Lexer(source).scan();
    std::vector<Diagnostic> diagnostics = lexed.diagnostics;
    ParseResult parsed;
    if (opts.mode != Mode::Tokens) {
        parsed = Parser(lexed.tokens).parse();
        diagnostics.insert(diagnostics.end(), parsed.diagnostics.begin(), parsed.diagnostics.end());
    }
    if (opts.mode == Mode::SemanticCheck || opts.mode == Mode::Diagnostics || query) {
        const auto resolution = resolve(*parsed.root);
        const auto types = check_types(*parsed.root, resolution);
        const auto flow = check_initialization(*parsed.root, resolution);
        const auto combined = editor_diagnostics(diagnostics, resolution, types, flow);
        if (opts.mode != Mode::Diagnostics) {
            for (const auto& d : combined) {
                const auto& at = d.span.begin;
                std::cerr << at.file << ':' << at.line << ':' << at.column << ": "
                          << resolution_severity_name(d.severity) << " [" << d.code << "]: " << d.message << '\n';
            }
        }
        if (opts.mode == Mode::Diagnostics) write_output(opts, diagnostics_json(combined));
        else if (opts.mode == Mode::Complete)
            write_output(opts, completion_json(complete(source, lexed.tokens, resolution, types, cursor)));
        else if (opts.mode == Mode::Hover) write_output(opts, hover_json(hover(resolution, types, cursor)));
        return editor_has_errors(combined) ? 1 : 0;
    }
    for (const auto& error : diagnostics) std::cerr << describe(error) << '\n';
    if (opts.mode == Mode::Check) return diagnostics.empty() ? 0 : 1;

    std::ostringstream output;
    if (opts.mode == Mode::Tokens) {
        for (const auto& token : lexed.tokens) {
            const auto& at = token.span.begin;
            output << bminor::quoted(at.file) << ':' << at.line << ':' << at.column << ' '
                   << token_name(token.kind) << ' ' << bminor::quoted(token.lexeme) << '\n';
        }
    } else if (opts.mode == Mode::Ast) {
        dump_ast(*parsed.root, output);
    } else {
        const auto styles = classify(lexed.tokens, parsed.root.get(), diagnostics);
        if (opts.mode == Mode::Html) render_html(source, lexed.tokens, styles, output);
        else render_ansi(lexed.tokens, styles, output);
    }
    write_output(opts, output.str());
    return diagnostics.empty() ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) {
    try {
        const auto opts = options(argc, argv);
        if (opts.help) {
            std::cout << usage;
            return 0;
        }
        return run(opts);
    } catch (const std::exception& error) {
        std::cerr << "bminor: " << error.what() << '\n';
        return 2;
    }
}
