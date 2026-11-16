#include "bminor/source.hpp"
#include "bminor/token.hpp"
#include "bminor/lexer.hpp"

#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace bminor;

namespace {

void check(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

LexResult scan(const std::string& text) {
    SourceFile source{"test.bminor", text};
    return Lexer(source).scan();
}

std::vector<Token> significant(const LexResult& result) {
    std::vector<Token> tokens;
    for (const auto& token : result.tokens) {
        if (!is_trivia(token.kind) && token.kind != TokenKind::End) tokens.push_back(token);
    }
    return tokens;
}

int failures = 0;
int cases = 0;

void test(const char* name, const std::function<void()>& body) {
    ++cases;
    try {
        body();
        std::cout << "PASS " << name << '\n';
    } catch (const std::exception& error) {
        ++failures;
        std::cerr << "FAIL " << name << ": " << error.what() << '\n';
    }
}

} // namespace

int main() {
    test("diagnostic positions and lossless quoted text", [] {
        Location at{"sample.bminor", 3, 8, 20};
        Diagnostic error{{at, at}, "lexer", "unknown character"};
        check(describe(error) == "sample.bminor:3:8: lexer error: unknown character",
              "source location missing from diagnostic");
        check(bminor::quoted("a\n\t\\\"") == "\"a\\n\\t\\\\\\\"\"", "incorrect escaping");
    });

    test("keyword priority and full identifier matching", [] {
        const auto result = scan("return returnValue _x1 true false trueValue 123");
        const auto tokens = significant(result);
        const std::vector<TokenKind> expected{TokenKind::KwReturn, TokenKind::Identifier,
            TokenKind::Identifier, TokenKind::Boolean, TokenKind::Boolean,
            TokenKind::Identifier, TokenKind::Integer};
        check(tokens.size() == expected.size(), "wrong token count");
        for (std::size_t i = 0; i < expected.size(); ++i)
            check(tokens[i].kind == expected[i], "wrong kind at " + std::to_string(i));
        check(tokens[1].lexeme == "returnValue", "identifier was split");
        check(result.diagnostics.empty(), "unexpected lexical error");
    });

    test("longest operators and comments preserve source", [] {
        const std::string source = "a<=b+++c!=d&&e||f; // note\r\n/* block\n */x:integer;";
        const auto result = scan(source);
        const auto tokens = significant(result);
        check(tokens[1].kind == TokenKind::LessEqual, "<= split");
        check(tokens[3].kind == TokenKind::PlusPlus && tokens[4].kind == TokenKind::Plus,
              "+++ must be ++ then +");
        std::string reconstructed;
        for (const auto& token : result.tokens) reconstructed += token.lexeme;
        check(reconstructed == source, "source bytes were discarded");
        check(tokens[tokens.size() - 4].span.begin.line == 3, "block-comment line tracking");
    });

    test("line endings, tab columns, and lexical recovery", [] {
        const auto result = scan("\t@\r\n$\nx");
        const auto tokens = significant(result);
        check(result.diagnostics.size() == 2, "must diagnose each invalid character");
        check(tokens[0].span.begin.column == 2, "tabs count as one source column");
        check(tokens[1].span.begin.line == 2, "CRLF counted twice");
        check(tokens[2].span.begin.line == 3 && tokens[2].lexeme == "x", "did not continue");
        check(scan("/* never closed").diagnostics.size() == 1, "missing block error");
        check(significant(scan(std::string(257, 'a')))[0].kind == TokenKind::Invalid,
              "identifier length limit missing");
    });

    std::cout << cases - failures << '/' << cases << " tests passed\n";
    return failures == 0 ? 0 : 1;
}
