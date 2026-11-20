#include "bminor/lexer.hpp"
#include "bminor/parser.hpp"
#include "bminor/render.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <sstream>
#include <stdexcept>

namespace {

using namespace bminor;

enum class Mode { Ansi, Html, Tokens, Ast, Check };

struct Options {
    Mode mode = Mode::Ansi;
    std::string input;
    std::string output;
    bool help = false;
};

const char* usage =
    "Usage: bminor [--format ansi|html | --tokens | --ast | --check] [-o FILE] SOURCE\n"
    "\n"
    "  --format ansi|html  Highlight source (default: ansi)\n"
    "  --tokens            Dump all tokens, including comments and whitespace\n"
    "  --ast               Dump the complete or recovered syntax tree\n"
    "  --check             Report lexical and syntax errors without rendering\n"
    "  -o FILE             Write output to FILE instead of standard output\n"
    "  -h, --help          Show this help\n"
    "\n"
    "Use - for standard input/output, or -- before a filename beginning with -.\n"
    "Exit codes: 0 success, 1 source errors, 2 command or file errors.\n";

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
                                   arg == "--ast" || arg == "--check")) {
            if (selected) throw std::runtime_error("choose only one output mode");
            if (arg == "--tokens") selected = Mode::Tokens;
            else if (arg == "--ast") selected = Mode::Ast;
            else if (arg == "--check") selected = Mode::Check;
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
    if (result.mode == Mode::Check && !result.output.empty())
        throw std::runtime_error("--check does not produce an output file");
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
    auto lexed = Lexer(source).scan();
    std::vector<Diagnostic> diagnostics = lexed.diagnostics;
    ParseResult parsed;
    if (opts.mode != Mode::Tokens) {
        parsed = Parser(lexed.tokens).parse();
        diagnostics.insert(diagnostics.end(), parsed.diagnostics.begin(), parsed.diagnostics.end());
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
