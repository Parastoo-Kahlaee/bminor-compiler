#include "bminor/source.hpp"
#include "bminor/token.hpp"
#include "bminor/lexer.hpp"
#include "bminor/ast.hpp"
#include "bminor/parser.hpp"
#include "bminor/highlight.hpp"
#include "bminor/render.hpp"

#include <algorithm>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <sstream>
#include <random>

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

ParseResult expression(const std::string& text) {
    const auto lexed = scan(text);
    check(lexed.diagnostics.empty(), "expression has lexical errors");
    return Parser(lexed.tokens).parse_expression();
}

ParseResult program(const std::string& text) {
    return Parser(scan(text).tokens).parse();
}

void check_metadata(const Node& node) {
    check(!node.type_annotation, "unexpected semantic type annotation");
    check(node.span.begin.file == "test.bminor" && node.span.begin.line >= 1 &&
          node.span.begin.column >= 1, "missing source location");
    check(node.span.end.offset >= node.span.begin.offset, "reversed span");
    std::size_t height = 1;
    for (const auto& child : node.children) {
        check(child->span.begin.offset >= node.span.begin.offset &&
              child->span.end.offset <= node.span.end.offset, "child span escapes its parent");
        check_metadata(*child);
        height = std::max(height, child->height + 1);
    }
    check(node.height == height && height <= 256, "incorrect or unbounded AST height");
}

void check_token_partition(const LexResult& lexed, const std::string& source) {
    std::size_t offset = 0, line = 1, column = 1;
    for (const auto& token : lexed.tokens) {
        check(token.span.begin.offset == offset && token.span.begin.line == line &&
              token.span.begin.column == column, "token gap or wrong starting location");
        check(token.lexeme == source.substr(offset, token.lexeme.size()), "token changed source bytes");
        for (unsigned char c : token.lexeme) {
            if (c == '\r') { ++line; column = 1; }
            else if (c == '\n') {
                if (offset == 0 || source[offset - 1] != '\r') ++line;
                column = 1;
            } else ++column;
            ++offset;
        }
        check(token.span.end.offset == offset && token.span.end.line == line &&
              token.span.end.column == column, "wrong token ending location");
    }
    check(offset == source.size() && lexed.tokens.back().kind == TokenKind::End, "source lost or EOF missing");
}

std::string strip_ansi(const std::string& text) {
    std::string plain;
    for (std::size_t i = 0; i < text.size();) {
        if (text[i] == '\x1b' && i + 1 < text.size() && text[i + 1] == '[') {
            const auto end = text.find('m', i + 2);
            check(end != std::string::npos, "unterminated ANSI sequence");
            i = end + 1;
        } else {
            plain += text[i++];
        }
    }
    return plain;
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

    test("quoted literals keep exact spelling and textbook escapes", [] {
        const auto result = scan(R"bm("hello\n\0\q\"" 'a' '\n' '\\' '\'' "")bm");
        const auto tokens = significant(result);
        check(result.diagnostics.empty(), "valid escaped literal rejected");
        check(tokens.size() == 6, "wrong literal count");
        check(tokens[0].kind == TokenKind::String && tokens[1].kind == TokenKind::Character,
              "literal kinds");
        check(tokens[0].lexeme == R"bm("hello\n\0\q\"")bm", "lost raw escape spelling");
        check(tokens[5].lexeme == "\"\"", "empty string lost");
    });

    test("literal errors recover at the next line", [] {
        const auto result = scan("\"unfinished\nx: integer; '' 'ab' \"ok\"");
        const auto tokens = significant(result);
        check(result.diagnostics.size() == 3, "missing literal diagnostics");
        check(tokens[0].kind == TokenKind::Invalid && tokens[1].lexeme == "x",
              "unterminated string swallowed later line");
        check(tokens.back().kind == TokenKind::String, "did not scan later valid literal");
        check(scan("\"trailing\\").diagnostics.size() == 1, "EOF escape not handled");
        check(scan("\"" + std::string(256, 'a') + "\"").diagnostics.empty(), "256-char string rejected");
        check(scan("\"" + std::string(257, 'a') + "\"").diagnostics.size() == 1, "string limit missing");
    });

    test("non-ASCII unknown characters and embedded null do not stop scanning", [] {
        const auto result = scan(std::string("\xc3\xa9") + std::string(1, '\0') + "x");
        const auto tokens = significant(result);
        check(result.diagnostics.size() == 2, "one diagnostic per unknown character expected");
        check(tokens[0].lexeme.size() == 2 && tokens[1].lexeme.size() == 1, "invalid spans");
        check(tokens.back().lexeme == "x", "stopped at null byte");
    });

    test("AST ownership, locations, and deferred type annotations", [] {
        Location start{"tree.bminor", 4, 2, 10};
        auto root = std::make_unique<Node>(NodeKind::ReturnStmt, Span{start, start});
        root->children.push_back(std::make_unique<Node>(NodeKind::IntegerLiteral,
                                                       Span{start, start}, "12"));
        check(!root->type_annotation && !root->children[0]->type_annotation,
              "phase one must leave semantic types unset");
        std::ostringstream out;
        dump_ast(*root, out);
        check(out.str().find("IntegerLiteral \"12\" @\"tree.bminor\":4:2 type=null") != std::string::npos,
              "AST dump lost location or literal value");
    });

    test("expression precedence and left associativity", [] {
        const auto result = expression("a-b-c*d");
        check(result.root && result.diagnostics.empty(), "expression rejected");
        const auto& node = *result.root;
        check(node.text == "-" && node.children[0]->text == "-" && node.children[1]->text == "*",
              "expected (a-b)-(c*d)");
        const auto logic = expression("a+b<c&&d||e");
        check(logic.root->text == "||" && logic.root->children[0]->text == "&&" &&
              logic.root->children[0]->children[0]->text == "<", "logical precedence");
    });

    test("assignment, exponentiation, and unary precedence", [] {
        const auto assigned = expression("a=b=2^3^4");
        check(assigned.root && assigned.root->children[1]->kind == NodeKind::AssignExpr,
              "assignment must be right associative");
        const auto& power = *assigned.root->children[1]->children[1];
        check(power.text == "^" && power.children[1]->text == "^", "power must associate right");
        const auto negated = expression("-2^2");
        check(negated.root->text == "^" && negated.root->children[0]->kind == NodeKind::UnaryExpr,
              "unary precedence must follow the baseline table");
    });

    test("calls, indexing, grouping, and postfix AST positions", [] {
        const auto result = expression("(f)(a[2], 3)++");
        check(result.root && result.diagnostics.empty(), "postfix expression rejected");
        const auto& call = *result.root->children[0];
        check(result.root->kind == NodeKind::PostfixExpr && call.kind == NodeKind::CallExpr,
              "call/postfix shape");
        check(call.children[1]->kind == NodeKind::IndexExpr, "index shape");
        check(call.span.begin.column == 1 && call.children[0]->span.begin.column == 1,
              "grouped expression must begin at its opening parenthesis");
        check(!expression("f(1,)").diagnostics.empty(), "trailing comma accepted");
    });

    test("declarations, function types, arrays, and initializers", [] {
        const auto result = program(R"bm(
            puts: function void (s: string);
            values: array [2] array [2] integer = {{1,2},{3,4}};
            visit: function integer (a: array [] integer, f: function integer (n: integer)) = {
                ch: char = '\n'; ok: boolean = true; text: string = "hello";
                return f(a[0]);
            }
        )bm");
        check(result.diagnostics.empty(), "valid declarations rejected");
        check(result.root->children.size() == 3, "declarations missing");
        check(result.root->children[0]->kind == NodeKind::FuncDecl &&
              result.root->children[0]->children.size() == 2, "prototype shape");
        check(result.root->children[1]->children[2]->kind == NodeKind::InitList,
              "array initializer shape");
        check_metadata(*result.root);
    });

    test("statement grammar and nearest-if else binding", [] {
        const auto result = program(R"bm(main: function integer () = {
            i: integer = 0;
            if (true) if (false) print 1; else print 2;
            for (i=0; i<3; i++) { print i, "\n"; }
            for (;;) ;
            print;
            return;
        })bm");
        check(result.diagnostics.empty(), "valid statements rejected");
        const auto& body = *result.root->children[0]->children[2];
        const auto& outer = *body.children[1];
        check(outer.children.size() == 2 && outer.children[1]->children.size() == 3,
              "else must bind to inner if");
        check(body.children[3]->kind == NodeKind::ForStmt &&
              body.children[3]->children[0]->kind == NodeKind::EmptyStmt, "omitted for expressions");
        check_metadata(*result.root);
    });

    test("phase boundary and rejected dialect extensions", [] {
        check(program("main: function integer () = { missing(1); return true; }").diagnostics.empty(),
              "phase one must not resolve names or type-check returns");
        check(!program("x: void;").diagnostics.empty(), "void variable accepted");
        check(!program("x: array [] integer;").diagnostics.empty(), "unsized variable array accepted");
        check(!program("main: function void () = { nested: function void () = {} }").diagnostics.empty(),
              "nested function definition accepted");
        check(!program("main: function void () = { while(true) ; }").diagnostics.empty(), "while extension accepted");
    });

    test("panic recovery keeps later statements and declarations", [] {
        const auto result = program(R"bm(} @
            bad: integer = ; good: integer = 2;
            main: function void () = {
                x: integer = 1
                return;
                y: array [2] integer = {1,,2};
                print "still here";
            }
            after: boolean = true;
        )bm");
        check(result.diagnostics.size() >= 4, "independent syntax errors not reported");
        check(result.root->children.size() == 3, "lost valid declarations after recovery");
        check(result.root->children[0]->children[0]->text == "good" &&
              result.root->children[2]->children[0]->text == "after", "declaration boundaries");
        const auto& body = *result.root->children[1]->children[2];
        check(body.children.size() == 2 && body.children[0]->kind == NodeKind::ReturnStmt &&
              body.children[1]->kind == NodeKind::PrintStmt, "initializer brace confused block recovery");
    });

    test("missing types preserve panic-mode synchronization tokens", [] {
        const auto before_brace = program("f: function void () = {\n    x:\n}\nafter: integer;\n");
        check(before_brace.diagnostics.size() == 1 && before_brace.root->children.size() == 2,
              "missing type swallowed the closing brace or later declaration");
        check(before_brace.root->children[0]->kind == NodeKind::FuncDecl &&
              before_brace.root->children[1]->children[0]->text == "after",
              "function and following declaration must survive");

        const auto before_return = program("f: function integer () = { x:\nreturn 0; }");
        check(before_return.diagnostics.size() == 1 && before_return.root->children.size() == 1,
              "missing type before return prevented recovery of the function");
        const auto& body = *before_return.root->children[0]->children[2];
        check(body.children.size() == 1 && body.children[0]->kind == NodeKind::ReturnStmt,
              "return after a missing type must survive");

        const auto before_declaration = program("x:\nafter: integer;\n");
        check(before_declaration.diagnostics.size() == 1 &&
              before_declaration.root->children.size() == 1 &&
              before_declaration.root->children[0]->children[0]->text == "after",
              "declaration after a missing type must survive");
    });

    test("malformed for headers do not become standalone statements", [] {
        const std::vector<std::string> headers{
            "for (i = ; i < 3; i++)",
            "for (i = 0; i < ; i++)",
            "for (i = 0; i < 3; i +)",
            "for (i = f(, 1); i < 3; i++)"
        };
        for (const auto& header : headers) {
            const std::string source = "main: function integer () = { i: integer; " +
                header + " { print i; } return 7; } after: integer;";
            const auto result = program(source);
            check(result.diagnostics.size() == 1, "for header caused cascading diagnostics: " + header);
            check(result.root->children.size() == 2, "lost following declaration");
            const auto& body = *result.root->children[0]->children[2];
            check(body.children.size() == 3 && body.children[1]->kind == NodeKind::ErrorStmt &&
                  body.children[1]->text == "for" &&
                  body.children[1]->children.empty() && body.children[2]->kind == NodeKind::ReturnStmt,
                  "damaged loop leaked its condition or body into the enclosing block");
            check(body.children[1]->span.begin.offset == source.find("for (") &&
                  body.children[1]->span.end.offset == source.find(" return 7;"),
                  "damaged loop span must include exactly its header and body");
            check_metadata(*result.root);
            const auto lexed = scan(source);
            std::ostringstream out;
            render_ansi(lexed.tokens, classify(lexed.tokens, result.root.get(), result.diagnostics), out);
            check(strip_ansi(out.str()) == source, "discarding a damaged AST region must not discard source text");
        }
    });

    test("for header recovery respects unbraced bodies and else ownership", [] {
        const auto unbraced = program("main: function integer () = { i: integer; "
            "for (i = ; i < 3; i++) if (true) print i; else print 0; i++; return 7; }");
        check(unbraced.diagnostics.size() == 1, "unbraced loop caused extra diagnostics");
        const auto& body = *unbraced.root->children[0]->children[2];
        check(body.children.size() == 4 && body.children[1]->kind == NodeKind::ErrorStmt &&
              body.children[2]->kind == NodeKind::ExprStmt && body.children[3]->kind == NodeKind::ReturnStmt,
              "discard exactly one loop body and keep following expression statements");

        const auto nested = program("main: function integer () = { i: integer; "
            "if (true) for (i = ; i < 3; i++) print i; else print 0; return 7; }");
        check(nested.diagnostics.size() == 1, "nested loop caused extra diagnostics");
        const auto& outer = *nested.root->children[0]->children[2]->children[1];
        check(outer.kind == NodeKind::IfStmt && outer.children.size() == 3 &&
              outer.children[1]->kind == NodeKind::ErrorStmt && outer.children[2]->kind == NodeKind::PrintStmt,
              "loop recovery stole the enclosing if's else");
    });

    test("unfinished for headers preserve enclosing boundaries", [] {
        const auto brace = program("main: function integer () = { i: integer; "
            "for (i = ; i < 3; i++ { print i; } return 7; } after: integer;");
        check(brace.diagnostics.size() == 1 && brace.root->children.size() == 2,
              "missing parenthesis prevented recovery at the loop body");
        check(brace.root->children[0]->children[2]->children.back()->kind == NodeKind::ReturnStmt,
              "lost return after recovered loop body");

        const auto closing = program("main: function void () = { for (i = ; i < 3; i++ } after: integer;");
        check(closing.diagnostics.size() == 1 && closing.root->children.size() == 2,
              "for header recovery swallowed its enclosing closing brace");

        const auto following = program("main: function void () = { for (i = ; i < 3; i++ return; }");
        check(following.diagnostics.size() == 1 &&
              following.root->children[0]->children[2]->children.back()->kind == NodeKind::ReturnStmt,
              "unfinished header swallowed a following return");
    });

    test("damaged for headers do not suppress independent body errors", [] {
        const auto result = program("main: function void () = { "
            "for (i = ; i < 3; i++) { x: ; print 1; } return; }");
        check(result.diagnostics.size() == 2, "must report both header and independent body errors");
        const auto& body = *result.root->children[0]->children[2];
        check(body.children.size() == 2 && body.children[0]->kind == NodeKind::ErrorStmt &&
              body.children[1]->kind == NodeKind::ReturnStmt, "body recovery escaped the damaged loop");
    });

    test("for headers missing their opening parenthesis recover as a unit", [] {
        for (const auto& header : {"for i=0; i<3; i++)", "for i=f(1); i<3; i++)",
                                   "for i=f(,1); i<3; i++)"}) {
            const auto result = program(std::string("main: function integer () = { i: integer; ") +
                header + " { print i; } return 0; } after: integer;");
            check(!result.diagnostics.empty() && result.root->children.size() == 2,
                  "missing '(' lost following declarations");
            const auto& body = *result.root->children[0]->children[2];
            check(body.children.size() == 3 && body.children[1]->kind == NodeKind::ErrorStmt &&
                  body.children[2]->kind == NodeKind::ReturnStmt,
                  "missing '(' leaked header or body fragments");
        }
    });

    test("missing body semicolons preserve the enclosing else", [] {
        for (const auto& header : {"for (i=0; i<3; i++)", "for (i=; i<3; i++)", "for i=0; i<3; i++)"}) {
            const auto result = program(std::string("main: function integer () = { i: integer; if (true) ") +
                header + " print i else print 0; return 7; } after: integer;");
            check(!result.diagnostics.empty() && result.root->children.size() == 2, "missing diagnostics or later code");
            const auto& body = *result.root->children[0]->children[2];
            check(body.children.size() == 3 && body.children[2]->kind == NodeKind::ReturnStmt,
                  "else branch escaped into the surrounding block");
            const auto& outer = *body.children[1];
            check(outer.kind == NodeKind::IfStmt && outer.children.size() == 3 &&
                  outer.children[2]->kind == NodeKind::PrintStmt, "enclosing if lost its else");
            check_metadata(*result.root);
        }
    });

    test("if header errors retain their own branch boundaries", [] {
        for (const auto& header : {"if (true && )", "if true)", "if (f(,1))"}) {
            const auto result = program(std::string("main: function integer () = { ") +
                header + " print 1; else print 2; return 0; } after: integer;");
            check(!result.diagnostics.empty() && result.root->children.size() == 2, "missing header error or later code");
            const auto& body = *result.root->children[0]->children[2];
            check(body.children.size() == 2 && body.children[0]->kind == NodeKind::ErrorStmt &&
                  body.children[0]->text == "if" && body.children[1]->kind == NodeKind::ReturnStmt,
                  "damaged if detached its branches");
        }
    });

    test("nested branch recovery follows nearest unmatched if", [] {
        const auto result = program("main: function void () = { "
            "if (true) if (false) print 1 else print 2 else print 3; return; }");
        check(result.diagnostics.size() == 2, "must report each missing semicolon once");
        const auto& outer = *result.root->children[0]->children[2]->children[0];
        check(outer.kind == NodeKind::IfStmt && outer.children.size() == 3 &&
              outer.children[2]->kind == NodeKind::PrintStmt, "outer else ownership");
        const auto& inner = *outer.children[1];
        check(inner.kind == NodeKind::IfStmt && inner.children.size() == 3 &&
              inner.children[1]->kind == NodeKind::ErrorStmt && inner.children[2]->kind == NodeKind::ErrorStmt,
              "inner branches must retain error placeholders");
        check_metadata(*result.root);
    });

    test("missing control bodies preserve delimiters and make progress", [] {
        const auto missing_then = program("main: function void () = { if (true) else print 2; return; }");
        check(missing_then.diagnostics.size() == 1, "missing then statement caused cascading errors");
        const auto& branch = *missing_then.root->children[0]->children[2]->children[0];
        check(branch.children.size() == 3 && branch.children[1]->kind == NodeKind::ErrorStmt &&
              branch.children[2]->kind == NodeKind::PrintStmt, "missing then consumed else");
        check_metadata(*missing_then.root);

        const auto missing_body = program("main: function void () = { for (;;) } after: integer;");
        check(missing_body.diagnostics.size() == 1 && missing_body.root->children.size() == 2,
              "missing loop body consumed its enclosing brace");
        check_metadata(*missing_body.root);
        const auto orphan = program("main: function void () = { else; return; }");
        check(!orphan.diagnostics.empty() && orphan.root->children[0]->children[2]->children.back()->kind == NodeKind::ReturnStmt,
              "orphan else must be consumed without looping");
    });

    test("deep and long expressions report limits and continue", [] {
        const auto result = program("main: function void () = { print " + std::string(2000, '(') +
            "1" + std::string(2000, ')') + "; return; } after: integer;");
        check(!result.diagnostics.empty() && result.root->children.size() == 2, "depth recovery failed");
        check(result.root->children[0]->children[2]->children.back()->kind == NodeKind::ReturnStmt,
              "lost later return");
        std::string chain = "1";
        for (int i = 0; i < 2000; ++i) chain += "+1";
        check(!expression(chain).diagnostics.empty(), "unbounded operator chain accepted");
    });

    test("deterministic malformed-input sweep terminates", [] {
        std::mt19937 random(40243);
        const std::string alphabet = "abc012:;(){}[],=+-*/!&|\"' \n@";
        for (int i = 0; i < 400; ++i) {
            std::string input;
            for (int j = 0; j < 150; ++j) input += alphabet[random() % alphabet.size()];
            const auto result = program(input);
            check(result.root != nullptr, "program recovery must return a tree");
        }
    });

    test("arbitrary bytes preserve token spans and bounded partial trees", [] {
        std::mt19937 random(20261120);
        for (int i = 0; i < 600; ++i) {
            std::string source;
            const auto length = random() % 400;
            for (std::size_t j = 0; j < length; ++j) source += static_cast<char>(random() % 256);
            const auto lexed = scan(source);
            check_token_partition(lexed, source);
            const auto parsed = Parser(lexed.tokens).parse();
            check_metadata(*parsed.root);
        }
    });

    test("single-character mutations remain recoverable and preserve rendering", [] {
        const std::vector<std::string> seeds{
            "f: function integer () = { i: integer; if(true) for(i=0;i<3;i++) print i; else print 0; return 7; } after: integer;",
            "a: array [2] array [2] integer = {{1,2},{3,4}}; f: function void (a: array [] integer);",
            "f: function void () = { print g(1,a[2]), \"<&>\"; for(;;) { return; } }"
        };
        for (const auto& seed : seeds) {
            for (std::size_t i = 0; i < seed.size(); ++i) {
                for (const auto& replacement : {"", ")", "}", ";", "@"}) {
                    std::string source = seed;
                    source.replace(i, 1, replacement);
                    const auto lexed = scan(source);
                    check_token_partition(lexed, source);
                    const auto parsed = Parser(lexed.tokens).parse();
                    check_metadata(*parsed.root);
                    auto diagnostics = lexed.diagnostics;
                    diagnostics.insert(diagnostics.end(), parsed.diagnostics.begin(), parsed.diagnostics.end());
                    std::ostringstream out;
                    render_ansi(lexed.tokens, classify(lexed.tokens, parsed.root.get(), diagnostics), out);
                    check(strip_ansi(out.str()) == source, "mutated input lost source during rendering");
                }
            }
        }
    });

    test("AST roles distinguish same-spelling function and variable names", [] {
        const auto lexed = scan(R"bm(foo: function integer (x: integer) = {
            foo: integer = 1; (foo)(x); print foo, "foo()"; return foo;
        })bm");
        const auto parsed = Parser(lexed.tokens).parse();
        check(parsed.diagnostics.empty(), "role sample rejected");
        const auto styles = classify(lexed.tokens, parsed.root.get(), {});
        std::vector<Style> names;
        for (std::size_t i = 0; i < lexed.tokens.size(); ++i)
            if (lexed.tokens[i].lexeme == "foo") names.push_back(styles[i]);
        check(names == std::vector<Style>{Style::Function, Style::Default, Style::Function,
                                         Style::Default, Style::Default},
              "function coloring must use AST positions, not a global spelling set");
    });

    test("required lexical colors and error precedence", [] {
        const auto lexed = scan("if integer true 42 'a' \"x\" + //comment\n@");
        const auto styles = classify(lexed.tokens, nullptr, lexed.diagnostics);
        const std::vector<Style> expected{Style::Keyword, Style::TypeName, Style::Number,
            Style::Number, Style::Text, Style::Text, Style::Operator, Style::Comment, Style::Error};
        std::vector<Style> actual;
        for (std::size_t i = 0; i < lexed.tokens.size(); ++i)
            if (lexed.tokens[i].kind != TokenKind::Whitespace && lexed.tokens[i].kind != TokenKind::End)
                actual.push_back(styles[i]);
        check(actual == expected, "missing highlighting category");
        check(style_info(Style::Keyword).bold && style_info(Style::Comment).italic &&
              style_info(Style::Error).underline, "required style flags missing");
        const auto names = scan("f: function void ();");
        const auto tree = Parser(names.tokens).parse();
        Diagnostic error{names.tokens[0].span, "parser", "example"};
        check(classify(names.tokens, tree.root.get(), {error})[0] == Style::Error,
              "error styling must override AST function styling");
    });

    test("ANSI rendering preserves bytes and required text styles", [] {
        const std::string source = "// comment\r\n\tf: function void () = { f(); print 42,true,'a',\"<&>\"; }";
        const auto lexed = scan(source);
        const auto parsed = Parser(lexed.tokens).parse();
        const auto styles = classify(lexed.tokens, parsed.root.get(), parsed.diagnostics);
        std::ostringstream out;
        render_ansi(lexed.tokens, styles, out);
        check(strip_ansi(out.str()) == source, "ANSI changed whitespace, CRLF, or final-newline state");
        check(out.str().find("\x1b[0;3;38;2;128;128;128") != std::string::npos, "comment italic missing");
        check(out.str().find("\x1b[0;1;38;2;86;156;214") != std::string::npos, "keyword bold blue missing");
        const auto invalid = scan("@\n");
        std::ostringstream errors;
        render_ansi(invalid.tokens, classify(invalid.tokens, nullptr, invalid.diagnostics), errors);
        check(errors.str().find("\x1b[0;4;38;2;244;71;71") != std::string::npos, "red underline missing");
        check(strip_ansi(errors.str()) == "@\n", "invalid source was lost");
    });

    test("standalone HTML escapes source and embeds the shared palette", [] {
        SourceFile source{"<sample&name>.bminor", "\n// <script>&\r\nx: string = \"<&>\";"};
        const auto lexed = Lexer(source).scan();
        const auto parsed = Parser(lexed.tokens).parse();
        std::ostringstream out;
        render_html(source, lexed.tokens, classify(lexed.tokens, parsed.root.get(), {}), out);
        const auto html = out.str();
        check(html.find("<pre class=\"source\"><code>\n") != std::string::npos,
              "leading source newline must follow a code element inside pre");
        check(html.find("&lt;script&gt;&amp;") != std::string::npos &&
              html.find("&#13;\n") != std::string::npos, "comment or CRLF not escaped");
        check(html.find("&lt;sample&amp;name&gt;.bminor") != std::string::npos, "filename not escaped");
        check(html.find("<script>") == std::string::npos && html.find("<link") == std::string::npos,
              "output must be standalone and free of injected markup");
        check(html.find(".num { color: #e99b56;") != std::string::npos, "orange numeric palette missing");
        check(html.find(".comment { color: #808080; font-style: italic;") != std::string::npos,
              "comment style missing");
        check(html.find(".error { color: #f44747; text-decoration: underline;") != std::string::npos,
              "error style missing");
    });

    test("HTML shows invalid NUL bytes with error styling", [] {
        const SourceFile source{"test.bminor", std::string(1, '\0') + "\nnext: integer;"};
        const auto lexed = Lexer(source).scan();
        const auto parsed = Parser(lexed.tokens).parse();
        const auto styles = classify(lexed.tokens, parsed.root.get(), lexed.diagnostics);
        std::ostringstream out;
        render_html(source, lexed.tokens, styles, out);
        const auto html = out.str();
        check(html.find('\0') == std::string::npos, "raw NUL in HTML would disappear in the browser");
        check(html.find("<span class=\"error\">&#x2400;</span>\nnext:") != std::string::npos,
              "visible NUL marker, error style, or following source is missing");
    });

    test("combined expression levels cannot create an unbounded AST", [] {
        std::string nested = "1";
        for (int level = 0; level < 20; ++level) {
            nested = '(' + nested + ')';
            for (int link = 0; link < 80; ++link) nested += "+1";
        }
        const auto result = program("x: integer = " + nested + "; after: integer;");
        check(!result.diagnostics.empty(), "total AST depth must be bounded");
        check(result.root->children.size() == 1 &&
              result.root->children[0]->children[0]->text == "after", "depth error must recover");
    });

    std::cout << cases - failures << '/' << cases << " tests passed\n";
    return failures == 0 ? 0 : 1;
}
