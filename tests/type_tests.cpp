#include "bminor/initialization.hpp"
#include "bminor/lexer.hpp"
#include "bminor/parser.hpp"
#include "bminor/type_checker.hpp"

#include <functional>
#include <iostream>
#include <random>
#include <stdexcept>

using namespace bminor;

namespace {

int cases = 0;
int failures = 0;

void check(bool value, const std::string& message) {
    if (!value) throw std::runtime_error(message);
}

void test(const char* name, const std::function<void()>& body) {
    ++cases;
    try { body(); std::cout << "PASS " << name << '\n'; }
    catch (const std::exception& e) { ++failures; std::cerr << "FAIL " << name << ": " << e.what() << '\n'; }
}

struct Fixture {
    ParseResult parsed;
    ResolutionResult resolved;
    TypeCheckResult types;
    std::vector<SemanticDiagnostic> warnings;
    bool syntax_ok;

    explicit Fixture(const std::string& text) : Fixture(Lexer({"test.bminor", text}).scan()) {}
    explicit Fixture(const LexResult& lexed)
        : parsed(Parser(lexed.tokens).parse()), resolved(resolve(*parsed.root)),
          types(check_types(*parsed.root, resolved)),
          warnings(check_initialization(*parsed.root, resolved)),
          syntax_ok(lexed.diagnostics.empty() && parsed.diagnostics.empty()) {}
};

std::string listing(const std::vector<SemanticDiagnostic>& diagnostics) {
    std::string text;
    for (const auto& d : diagnostics)
        text += " " + std::string(semantic_code_name(d.code)) + "@" + std::to_string(d.span.begin.line) +
                ":" + std::to_string(d.span.begin.column);
    return text;
}

// Wraps statements in a void function.
std::string body(const std::string& statements) {
    return "f: function void () = {\n" + statements + "\n}\n";
}

// The program must be syntactically valid and produce exactly these type errors.
void expect(const std::string& source, const std::vector<SemanticCode>& codes) {
    const Fixture f(source);
    check(f.syntax_ok, "fixture syntax invalid: " + source);
    std::vector<SemanticCode> actual;
    for (const auto& d : f.types.diagnostics) actual.push_back(d.code);
    check(actual == codes, "unexpected diagnostics for: " + source + " ->" + listing(f.types.diagnostics));
}

void valid(const std::string& source) { expect(source, {}); }

// Number of use-before-initialization warnings for statements in a function.
void warns(const std::string& statements, std::size_t count) {
    const Fixture f(body(statements));
    check(f.syntax_ok, "fixture syntax invalid: " + statements);
    check(f.warnings.size() == count, "expected " + std::to_string(count) + " warnings for: " +
          statements + " ->" + listing(f.warnings));
}

const Node* find(const Node& node, NodeKind kind, const std::string& text) {
    if (node.kind == kind && node.text == text) return &node;
    for (const auto& child : node.children)
        if (const auto* found = find(*child, kind, text)) return found;
    return nullptr;
}

} // namespace

int main() {
    using C = SemanticCode;

    test("structural types compare element, size, result and parameters", [] {
        const auto integer = make_scalar(TypeKind::Integer);
        const auto character = make_scalar(TypeKind::Char);
        const auto four = make_array(integer, 4);
        check(same_type(four, make_array(integer, 4)), "equal arrays");
        check(!same_type(four, make_array(integer, 5)), "size is part of the type");
        check(!same_type(four, make_array(character, 4)), "element is part of the type");
        check(accepts(make_array(integer, std::nullopt), four), "array [] accepts any size");
        check(!accepts(four, make_array(integer, std::nullopt)), "a sized parameter needs that size");
        check(!same_type(make_function(integer, {integer}), make_function(integer, {character})), "parameters");
        check(!same_type(make_function(integer, {}), make_function(character, {})), "result");
        check(to_string(make_function(integer, {four})) == "function integer (array [4] integer)", "spelling");
    });

    test("literals and expressions are annotated", [] {
        const Fixture f(body("print 1, true, 'a', \"s\", 1 < 2, 2 + 3;"));
        const auto expect_type = [&](NodeKind kind, const std::string& text, const std::string& type) {
            const auto* node = find(*f.parsed.root, kind, text);
            check(node && node->type_annotation == type && to_string(f.types.type_of(*node)) == type,
                  "annotation of " + text);
        };
        expect_type(NodeKind::IntegerLiteral, "1", "integer");
        expect_type(NodeKind::BooleanLiteral, "true", "boolean");
        expect_type(NodeKind::CharLiteral, "'a'", "char");
        expect_type(NodeKind::StringLiteral, "\"s\"", "string");
        expect_type(NodeKind::BinaryExpr, "<", "boolean");
        expect_type(NodeKind::BinaryExpr, "+", "integer");
    });

    test("arithmetic, logical and unary operators accept only their types", [] {
        valid(body("x: integer = -(1 + 2 * 3 / 4 % 5 ^ 2); x++; x--; b: boolean = !true && false || true;"));
        for (const auto* op : {"+", "-", "*", "/", "%", "^"})
            expect(body("print 'a' " + std::string(op) + " 1;"), {C::InvalidOperand});
        expect(body("print 1 && true;"), {C::InvalidOperand});
        expect(body("print !1;"), {C::InvalidOperand});
        expect(body("print -true;"), {C::InvalidOperand});
        expect(body("c: char = 'a'; c++;"), {C::InvalidOperand});
    });

    test("ordering is integer only and equality needs identical scalar types", [] {
        valid(body("print 1 <= 2, 'a' == 'b', \"x\" != \"y\", true == false;"));
        expect(body("print 'a' < 1;"), {C::InvalidOperand});
        expect(body("print 1 == true;"), {C::InvalidOperand});
        expect("a: array [1] integer;\n" + body("print a == a;"), {C::InvalidOperand});
        expect("g: function void () = { print g() == g(); }", {C::InvalidOperand});
        expect("g: function void () = { print g == g; }", {C::InvalidOperand});
    });

    test("assignment needs a scalar lvalue of exactly the same type", [] {
        valid(body("x: integer; y: integer; x = y = 1; (x) = 2; (x)++;"));
        valid("a: array [2] array [2] char;\n" + body("a[0][1] = 'z';"));
        expect(body("x: integer; x = 'a';"), {C::TypeMismatch});
        expect(body("1 = 2;"), {C::NotAssignable});
        expect(body("x: integer; (x + 1) = 2;"), {C::NotAssignable});
        expect(body("x: integer; -x++;  (x++)++;"), {C::NotAssignable});
        expect("a: array [1] integer;\n" + body("a = a;"), {C::NotAssignable});
        expect("g: function void () = { g = g; }", {C::NotAssignable});
        expect("s: string = \"ab\";\n" + body("s[0] = 'c';"), {C::InvalidIndex});
    });

    test("array access checks the base, the index and the element", [] {
        expect(body("x: integer = 0; print x[0];"), {C::InvalidIndex});
        expect("a: array [2] integer;\n" + body("print a[true];"), {C::InvalidIndex});
        expect("a: array [2] integer;\n" + body("a[0] = false;"), {C::TypeMismatch});
    });

    test("initializers match shape, length and element type", [] {
        valid("a: array [2] array [2] integer = {{1, 2}, {3, 4}};\nb: array [1+1] boolean = {true, false};");
        expect("x: integer = \"hi\";", {C::TypeMismatch});
        expect("a: array [2] integer = {1};", {C::InvalidInitializer});
        expect("a: array [1] integer = {'a'};", {C::TypeMismatch});
        expect("a: array [1] integer = 1;", {C::InvalidInitializer});
        expect("x: integer = {1};", {C::InvalidInitializer});
        expect("a: integer = 1;\nb: integer = a;", {C::NonConstantInitializer});
        valid(body("a: integer = 1; b: integer = a;"));
    });

    test("array sizes are positive integer constants", [] {
        valid("a: array [2 * 3 - 4] integer = {1, 2};");
        expect("a: array [0] integer;", {C::InvalidArraySize});
        expect("a: array [-1] integer;", {C::InvalidArraySize});
        expect("a: array [1 / 0] integer;", {C::InvalidArraySize});
        expect("a: array [true] integer;", {C::InvalidArraySize});
        expect("a: array [9223372036854775807 + 1] integer;", {C::InvalidArraySize});
        expect(body("n: integer = 2; a: array [n] integer;"), {C::InvalidArraySize});
        valid("g: function void (n: integer, a: array [n] integer);");
        expect("g: function void (a: array [1] function void ());", {C::InvalidElementType});
    });

    test("integer literals are limited to signed 64 bits", [] {
        valid("a: integer = 9223372036854775807;\nb: integer = -9223372036854775808;");
        expect("a: integer = 9223372036854775808;", {C::IntegerOverflow});
    });

    test("calls check the callee, arity and argument types", [] {
        const std::string g = "g: function integer (x: integer, c: char);\n";
        valid(g + body("print g(1, 'a') + 1;"));
        expect(g + body("print g(1);"), {C::ArgumentCount});
        expect(g + body("print g(1, 2);"), {C::ArgumentType});
        expect(g + body("print g(true, 2);"), {C::ArgumentType, C::ArgumentType});
        expect(body("x: integer = 0; x();"), {C::NotCallable});
    });

    test("array and function arguments are compared structurally", [] {
        const std::string g = "g: function void (a: array [] integer);\n";
        valid(g + "a: array [3] integer;\n" + body("g(a);"));
        expect(g + "a: array [3] char;\n" + body("g(a);"), {C::ArgumentType});
        expect("g: function void (a: array [2] integer);\na: array [3] integer;\n" + body("g(a);"),
               {C::ArgumentType});
        const std::string apply = "apply: function integer (op: function integer (v: integer)) = { return op(1); }\n";
        valid(apply + "id: function integer (n: integer) = { return n; }\n" + body("print apply(id);"));
        expect(apply + "bad: function integer (c: char) = { return 0; }\n" + body("print apply(bad);"),
               {C::ArgumentType});
    });

    test("return statements match the enclosing function", [] {
        valid("a: function void () = { return; }\nb: function char () = { return 'b'; }");
        expect("a: function void () = { return 1; }", {C::ReturnType});
        expect("a: function integer () = { return; }", {C::ReturnType});
        expect("a: function integer () = { if (true) { return true; } return 0; }", {C::ReturnType});
        expect("main: function void () = {}", {C::MainSignature});
    });

    test("control conditions must be boolean", [] {
        valid(body("i: integer; for (;;) {} for (i = 0; i < 3; i++) if (i == 1) print i;"));
        expect(body("if (1) print 1;"), {C::NonBooleanCondition});
        expect(body("for (; 'a';) {}"), {C::NonBooleanCondition});
    });

    test("print rejects void, array and function values", [] {
        expect("a: array [1] integer;\ng: function void () = { print a, g, g(); }",
               {C::InvalidPrint, C::InvalidPrint, C::InvalidPrint});
    });

    test("prototypes and definitions must agree structurally", [] {
        valid("g: function integer (a: array [] integer);\n"
              "g: function integer (other: array [] integer) = { return other[0]; }");
        expect("g: function integer ();\ng: function char () = { return 'a'; }", {C::SignatureMismatch});
        expect("g: function void (a: integer);\ng: function void (a: char);", {C::SignatureMismatch});
        expect("g: function void (a: integer);\ng: function void ();", {C::SignatureMismatch});
        expect("g: function void (a: array [2] integer);\ng: function void (a: array [3] integer);",
               {C::SignatureMismatch});
    });

    test("a call uses the declaration visible at that point", [] {
        const Fixture f("g: function void (a: integer);\n" + body("g(1);") +
                        "g: function void (a: char) = {}\n");
        check(f.types.diagnostics.size() == 1 && f.types.diagnostics[0].code == C::SignatureMismatch,
              listing(f.types.diagnostics));
        check(f.types.diagnostics[0].related_span.has_value(), "related declaration");
    });

    test("errors are reported once and do not cascade", [] {
        expect(body("x: integer = missing + 1; if (nothing) print -ghost; absent(1)[2] = 3;"), {});
        expect(body("x: integer = (1 + true) * 2 - 3;"), {C::InvalidOperand});
        expect("a: array [0] integer = {1};\n" + body("a[0] = 1; print a[0] + 1;"), {C::InvalidArraySize});
        expect(body("b: boolean = 1 < 'a';"), {C::InvalidOperand});
        expect("x: integer = missing;\na: array [1] integer = {ghost};", {});
        expect("a: array [99999999999999999999] integer;", {C::IntegerOverflow});
        expect("g: function integer (x: integer);\n" + body("print g(true) + 1;"), {C::ArgumentType});
    });

    test("independent errors are all reported in source order", [] {
        expect(body("x: integer = true;\nif (x) print 1 + 'a';\nreturn x;"),
               {C::TypeMismatch, C::NonBooleanCondition, C::InvalidOperand, C::ReturnType});
    });

    test("reads before writes and self-initializers warn", [] {
        warns("x: integer; print x;", 1);
        warns("x: integer; x = 1; print x;", 0);
        warns("x: integer = x + 1;", 1);
        warns("x: integer; x = x;", 1);
        warns("x: integer; x++; print x;", 1);
        warns("x: integer; y: integer; x = y = 1; print x + y;", 0);
        warns("x: integer; print (x = 1) + x;", 0);
    });

    test("parameters, globals and arrays are initialized by the language", [] {
        const Fixture f("g: integer;\nh: function void (p: integer) = { a: array [2] integer; print g, p, a[0]; }");
        check(f.warnings.empty(), listing(f.warnings));
    });

    test("branch joins require an assignment on every path", [] {
        const std::string x = "x: integer; c: boolean = true; ";
        warns(x + "if (c) x = 1; print x;", 1);
        warns(x + "if (c) x = 1; else x = 2; print x;", 0);
        warns(x + "if (c) {} else x = 2; print x;", 1);
        warns(x + "if (c) return; else x = 2; print x;", 0);
        warns(x + "if (c && (x = 1) == 1) {} print x;", 1);
        warns(x + "return; print x;", 0);
    });

    test("loop bodies and steps may execute zero times", [] {
        const std::string x = "x: integer; i: integer; ";
        warns(x + "for (i = 0; i < 2; i++) x = 1; print x;", 1);
        warns(x + "for (x = 0; x < 2; x++) {} print x;", 0);
        warns(x + "for (i = 0; i < 2; x = 1) {} print x;", 1);
        warns(x + "for (i = 0; i < 2; i = i + x) x = 1;", 0);
        warns(x + "for (i = 0; i < 2; i++) { print x; x = 1; }", 1);
        warns(x + "for (;;) { x = 1; } print x;", 0);
        warns("i: integer; for (i = 0; i < 2; i++) { y: integer; print y; y = 1; }", 1);
    });

    test("shadowed variables are tracked by symbol identity", [] {
        warns("x: integer = 1; { x: integer; print x; } print x;", 1);
        warns("x: integer; { x: integer; x = 1; } print x;", 1);
    });

    test("malformed inputs never crash the semantic passes", [] {
        const std::string source = "g: function integer (a: array [] integer);\n"
            "main: function integer () = { x: integer; y: array [2] integer = {1, 2}; "
            "if (x < 1) x = g(y); for (;;) print y[x], 'c', \"s\"; return x; }";
        for (std::size_t i = 0; i < source.size(); ++i) {
            auto mutated = source;
            mutated.erase(i, 1);
            const Fixture f(mutated);
        }
        std::mt19937 random(2026);
        const std::string alphabet = "abx:;=(){}[]+-*<!&,'\" 0129\nfi";
        for (int round = 0; round < 500; ++round) {
            std::string text = "f: function void () = {";
            for (int i = 0; i < 80; ++i) text += alphabet[random() % alphabet.size()];
            const Fixture f(text + "}");
        }
    });

    std::cout << cases - failures << '/' << cases << " type and initialization tests passed\n";
    return failures ? 1 : 0;
}
