#include "bminor/lexer.hpp"
#include "bminor/parser.hpp"
#include "bminor/resolver.hpp"

#include <algorithm>
#include <random>

#include <functional>
#include <iostream>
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
Location at(std::size_t column, const std::string& file = "test.bminor") {
    return {file, 1, column, column - 1};
}
Symbol entry(const std::string& name, std::size_t column) {
    Symbol symbol{};
    symbol.name = name;
    symbol.kind = SymbolKind::Variable;
    symbol.definition_loc = at(column);
    Declaration decl{};
    decl.name_span = {at(column), at(column + name.size())};
    decl.visible_from = at(column + name.size());
    symbol.declarations.push_back(decl);
    return symbol;
}

struct Fixture {
    SourceFile source;
    LexResult lexed;
    ParseResult parsed;
    ResolutionResult resolved;
    explicit Fixture(std::string text)
        : source{"test.bminor", std::move(text)}, lexed(Lexer(source).scan()),
          parsed(Parser(lexed.tokens).parse()), resolved(resolve(*parsed.root)) {}
    Location position(const std::string& text, std::size_t occurrence = 0) const {
        std::size_t offset = 0;
        for (std::size_t i = 0; i <= occurrence; ++i) {
            offset = source.text.find(text, i ? offset + 1 : 0);
            check(offset != std::string::npos, "fixture position missing: " + text);
        }
        Location position{source.name, 1, 1, offset};
        for (std::size_t i = 0; i < offset; ++i) {
            if (source.text[i] == '\r') { ++position.line; position.column = 1; }
            else if (source.text[i] == '\n') {
                if (!i || source.text[i-1] != '\r') ++position.line;
                position.column = 1;
            } else ++position.column;
        }
        return position;
    }
    std::size_t count(ResolutionCode code) const {
        return std::count_if(resolved.diagnostics.begin(), resolved.diagnostics.end(),
                             [&](const auto& d) { return d.code == code; });
    }
    const Symbol& symbol(const std::string& name, std::size_t occurrence = 0) const {
        for (const auto& symbol : resolved.table.symbols()) {
            if (symbol.name == name) {
                if (occurrence == 0) return symbol;
                --occurrence;
            }
        }
        throw std::runtime_error("missing symbol: " + name);
    }
    void valid_parse() const {
        check(lexed.diagnostics.empty() && parsed.diagnostics.empty(), "fixture syntax invalid");
    }
};
}

int main() {
    test("scope lookup respects declaration order and preserves outer bindings", [] {
        SymbolTable table({at(1), at(100)});
        const auto outer = *table.insert(0, entry("x", 1));
        const auto child = table.add_scope(ScopeKind::Block, 0, {at(10), at(50)});
        const auto inner = *table.insert(child, entry("x", 20));
        check(table.lookup(child, "x", at(15)) == outer, "later local hides outer too early");
        check(table.lookup(child, "x", at(25)) == inner, "nearest declaration not selected");
        check(!table.insert(child, entry("x", 30)), "duplicate overwrote the first symbol");
        check(table.lookup(0, "x", at(60)) == outer, "inner binding leaked");
        check(!table.lookup(child, "missing", at(25)), "unknown name resolved");
        check(!table.lookup(child, "x", at(25, "other.bminor")), "filename ignored");
    });
    test("cursor queries handle shadowing, boundaries, and source filenames", [] {
        SymbolTable table({at(1), at(100)});
        const auto x = *table.insert(0, entry("x", 1));
        table.insert(0, entry("z", 70));
        const auto block = table.add_scope(ScopeKind::Block, 0, {at(10), at(50)});
        const auto local = *table.insert(block, entry("x", 20));
        table.insert(block, entry("a", 30));
        check(table.scope_at(at(10)) == block && table.scope_at(at(50)) == 0, "half-open scope boundaries");
        check(table.visible_symbols(at(15)) == std::vector<SymbolId>{x}, "future local visible");
        check(table.visible_symbols(at(25)) == std::vector<SymbolId>{local}, "shadowed name duplicated");
        const auto visible = table.visible_symbols(at(40));
        check(visible.size() == 2 && table.symbol(visible[0]).name == "a", "deterministic name ordering");
        check(!table.scope_at(at(101)) && !table.scope_at(at(20, "other")), "invalid position accepted");
        check(table.scope_at(at(100)) == 0, "EOF cursor rejected");
        SymbolTable empty({at(1), at(1)});
        check(empty.scope_at(at(1)) == 0, "empty source cursor rejected");
    });
    test("declared types retain syntax and nested function signatures", [] {
        SourceFile source{"test.bminor", "f: function integer (a: array [] array [2] char, g: function void (x: boolean));"};
        auto tokens = Lexer(source).scan();
        auto parsed = Parser(tokens.tokens).parse();
        check(parsed.diagnostics.empty(), "fixture failed to parse");
        const auto& type = *parsed.root->children[0]->children[1];
        const auto value = declared_type(type);
        const auto signature = function_signature(type);
        check(value.syntax == &type, "type syntax lost");
        check(value.spelling == "function integer (array [] array [2] char, function void (boolean))", "incorrect type expression");
        check(signature.return_type.spelling == "integer" && signature.parameter_types.size() == 2, "signature lost");
    });

    test("globals, parameters, blocks and every required symbol field", [] {
        Fixture f("g: integer = 1; fun: function integer (p: integer) = { x: integer; { y: integer = p; print y; } return g; }");
        f.valid_parse();
        check(!f.resolved.has_errors(), "valid declarations failed");
        const auto& g = f.symbol("g");
        const auto& p = f.symbol("p");
        const auto& x = f.symbol("x");
        check(g.kind == SymbolKind::Variable && g.type.spelling == "integer" && g.type.syntax, "global metadata");
        check(g.scope == 0 && g.definition_loc.file == "test.bminor" && g.definition_loc.column == 1, "definition location");
        check(g.is_initialized && g.is_used && g.references.size() == 1, "global usage");
        check(p.kind == SymbolKind::Parameter && p.is_initialized && p.is_used, "parameter metadata");
        check(!x.is_initialized && !x.is_used && x.scope == p.scope, "function body must share parameter scope");
        check(f.resolved.table.scope(f.symbol("y").scope).parent == x.scope, "nested block parent");
        const auto& fun = f.symbol("fun");
        check(fun.signature && fun.signature->return_type.spelling == "integer" &&
              fun.signature->parameter_types.size() == 1 && fun.implementation_loc, "function metadata");
        check(f.count(ResolutionCode::UnusedVariable) == 1, "unused variable reporting");
    });
    test("shadowing binds every reference to the closest distinct declaration", [] {
        Fixture f("x: integer; f: function void () = { print x; x: integer; { x: boolean; print x; } print x; }");
        f.valid_parse();
        check(f.count(ResolutionCode::Shadowing) == 2 && !f.resolved.has_errors(), "shadowing severity");
        for (std::size_t i = 0; i < 3; ++i) check(f.symbol("x", i).references.size() == 1, "references mixed by spelling");
        check(f.resolved.symbol_at(f.position("x;", 0)) == f.symbol("x").id, "early use must bind outer");
        check(f.resolved.symbol_at(f.position("x;", 1)) == f.symbol("x", 2).id, "inner use must bind inner");
        for (const auto& d : f.resolved.diagnostics) {
            if (d.code == ResolutionCode::Shadowing)
                check(d.severity == ResolutionSeverity::Warning && d.related_span, "shadow warning location");
        }
    });
    test("same-scope duplicate errors do not replace original symbols", [] {
        Fixture f("x: integer; x: boolean; f: function void (p: integer, p: boolean) = { p: char; x: integer; x: string; print p, x; }");
        check(f.count(ResolutionCode::DuplicateDeclaration) == 4, "duplicate variables/parameters missed");
        check(f.symbol("x").type.spelling == "integer" && f.symbol("p").type.spelling == "integer", "original overwritten");
        check(f.resolved.has_errors(), "duplicates not errors");
        for (const auto& d : f.resolved.diagnostics) if (d.code == ResolutionCode::DuplicateDeclaration)
            check(d.severity == ResolutionSeverity::Error && d.related_span, "duplicate diagnostic details");
    });
    test("later globals are collected but unavailable before their declaration", [] {
        Fixture f("f: function integer () = { return later; } later: integer = 1; g: function integer () = { return later; }");
        check(f.count(ResolutionCode::UndefinedSymbol) == 1, "forward global use accepted");
        check(f.symbol("later").references.size() == 1, "invalid forward reference was bound");
    });
    test("forward function calls require prototypes and self recursion works", [] {
        Fixture bad("a: function void () = { b(); } b: function void () = {}");
        check(bad.count(ResolutionCode::UndefinedSymbol) == 1, "call before declaration accepted");
        Fixture good("b: function void (); a: function void () = { b(); a(); } b: function void () = { a(); }");
        check(!good.resolved.has_errors(), "prototyped forward call or recursion rejected");
        check(good.symbol("b").declarations.size() == 2 && good.symbol("b").references.size() == 1, "prototype not merged");
        check(good.symbol("a").references.size() == 2, "recursion references missing");
    });
    test("function redeclarations retain signatures for the type-checking pass", [] {
        Fixture f("f: function integer (a: integer); f: function boolean (b: char); f: function integer (c: integer) = { return c; }");
        check(!f.resolved.has_errors(), "resolver attempted type compatibility checking");
        const auto& function = f.symbol("f");
        check(function.declarations.size() == 3 && function.implementation_loc, "declaration history missing");
        check(function.declarations[1].signature->return_type.spelling == "boolean", "conflicting signature discarded");
        check(function.declarations[0].signature->parameter_types[0].spelling == "integer" &&
              function.declarations[1].signature->parameter_types[0].spelling == "char", "parameter types discarded");
        check(f.symbol("a").scope != f.symbol("b").scope && f.symbol("b").scope != f.symbol("c").scope, "prototype parameters leaked");
    });
    test("duplicate definitions and function-variable collisions are errors", [] {
        Fixture f("f: function void () = {} f: function void () = { missing(); } x: integer; x: function void (); f: integer;");
        check(f.count(ResolutionCode::DuplicateDeclaration) == 3, "redefinition/collision missed");
        check(f.count(ResolutionCode::UndefinedSymbol) == 1, "duplicate body was not checked");
        check(f.symbol("f").declarations.size() == 1, "duplicate definition replaced valid one");
    });
    test("prototype parameters and nested function-type parameters stay local", [] {
        Fixture f("f: function void (cb: function integer (hidden: integer)); g: function void () = { print cb, hidden; }");
        check(f.count(ResolutionCode::UndefinedSymbol) == 2, "prototype parameters escaped");
        const auto& cb = f.symbol("cb");
        check(cb.kind == SymbolKind::Parameter && cb.signature, "function-valued parameter misclassified");
        const auto visible = f.resolved.table.visible_symbols(f.position("print"));
        check(visible.size() == 2, "prototype parameter exposed to completion");
    });
    test("sibling block locals do not escape their scopes", [] {
        Fixture f("f: function void () = { { x: integer; print x; } { print x; } print x; }");
        check(f.count(ResolutionCode::UndefinedSymbol) == 2 && f.symbol("x").references.size() == 1, "sibling/block leakage");
    });
    test("read, write, and read-write references drive unused-variable information", [] {
        Fixture f("f: function void () = { writeonly: integer; read: integer; both: integer; writeonly = 1; (read) = 2; print read; both++; }");
        check(f.count(ResolutionCode::UnusedVariable) == 1, "write-only variable incorrectly considered read");
        check(f.symbol("writeonly").references[0].access == AccessKind::Write, "assignment mode");
        check(f.symbol("read").references.size() == 2 && f.symbol("read").is_used, "grouped assignment/read");
        check(f.symbol("both").references[0].access == AccessKind::ReadWrite && f.symbol("both").is_used, "postfix access");
        check(!f.symbol("writeonly").is_initialized, "resolver incorrectly performed flow analysis");
    });
    test("array sizes, indices, and nested initializers resolve their references", [] {
        Fixture f("n: integer = 2; f: function void (p: integer) = { a: array [n] integer = {p, n}; i: integer = 0; a[i] = p; print a[i]; }");
        f.valid_parse();
        check(!f.resolved.has_errors(), "array fixture failed");
        check(f.symbol("n").references.size() == 2 && f.symbol("p").references.size() == 2, "bounds/initializer references missing");
        check(f.symbol("i").references.size() == 2 && f.symbol("i").is_used, "index must be read even on assignment");
        check(f.symbol("a").references[0].access == AccessKind::Write && f.symbol("a").references[1].access == AccessKind::Read, "element access modes");
        check(f.symbol("a").is_initialized, "array initial state");
    });
    test("initialization flags distinguish globals, parameters, arrays, and scalar locals", [] {
        Fixture f("g: integer; f: function void (p: integer) = { a: array [2] integer; x: integer; y: integer = 1; }");
        check(f.symbol("g").is_initialized && f.symbol("p").is_initialized && f.symbol("a").is_initialized,
              "implicit global/array initialization or parameter state missing");
        check(!f.symbol("x").is_initialized && f.symbol("y").is_initialized, "local declaration state");
    });
    test("name lookup begins after the declarator but before its initializer", [] {
        Fixture f("n: integer = 2; f: function void () = { n: array [n] integer; x: integer = x; }");
        check(!f.resolved.has_errors(), "declaration visibility point incorrect");
        check(f.symbol("n").references.size() == 1 && f.symbol("n", 1).references.empty(), "array bound must use outer n");
        check(f.symbol("x").references.size() == 1, "self-initialization is a flow issue, not an undefined name");
    });
    test("if, for, calls, returns and omitted clauses are all traversed", [] {
        Fixture f("f: function integer (p: integer) = { i: integer; for (i = 0; i < p; i++) { if (p > i) print f(i); else print p; } for (;;) ; return i; }");
        f.valid_parse();
        check(!f.resolved.has_errors() && f.symbol("i").references.size() == 6, "control-flow references missing");
        check(f.symbol("p").references.size() == 3 && f.symbol("f").references.size() == 1, "condition/call traversal");
    });
    test("independent name errors accumulate without stopping analysis", [] {
        Fixture f("f: function void () = { missing = absent(other); good: integer = 1; print good, unknown; }");
        check(f.count(ResolutionCode::UndefinedSymbol) == 4, "stopped at first name error");
        check(f.symbol("good").is_used, "later valid statement skipped");
        for (const auto& d : f.resolved.diagnostics) if (d.code == ResolutionCode::UndefinedSymbol)
            check(d.span.end.offset > d.span.begin.offset && d.span.begin.file == f.source.name, "missing precise range");
    });
    test("recovered syntax errors do not prevent analysis of surviving nodes", [] {
        Fixture f("bad: integer = ; good: integer = 1; f: function void () = { if (true && ) print 0; print good, missing; }");
        check(!f.parsed.diagnostics.empty(), "fixture should contain parser errors");
        check(f.count(ResolutionCode::UndefinedSymbol) == 1 && f.symbol("good").is_used, "partial AST not analyzed");
    });
    test("hover binds declaration names and uses with precise half-open ranges", [] {
        Fixture f("x: integer; f: function void () = { x: boolean; print x; }");
        check(f.resolved.symbol_at(f.position("x:")) == f.symbol("x").id, "global declaration hover");
        check(f.resolved.symbol_at(f.position("x:", 1)) == f.symbol("x", 1).id, "local declaration hover");
        check(f.resolved.symbol_at(f.position("x;")) == f.symbol("x", 1).id, "shadowed use hover");
        auto colon = f.position("x:"); ++colon.column;
        check(!f.resolved.symbol_at(colon) && !f.resolved.symbol_at(f.position("print")), "punctuation/keyword hover");
    });
    test("completion queries omit future locals and hidden names", [] {
        Fixture f("x: integer; f: function void (p: integer) = { print x; x: boolean; print x; future: char; }");
        auto visible = f.resolved.table.visible_symbols(f.position("print"));
        check(visible.size() == 3 && std::find(visible.begin(), visible.end(), f.symbol("x").id) != visible.end(), "early visibility");
        visible = f.resolved.table.visible_symbols(f.position("print", 1));
        check(visible.size() == 3 && std::find(visible.begin(), visible.end(), f.symbol("x", 1).id) != visible.end(), "late visibility");
        check(std::find(visible.begin(), visible.end(), f.symbol("future").id) == visible.end(), "future declaration exposed");
    });
    test("cursor queries use line-column coordinates, including CRLF and leading trivia", [] {
        Fixture f("\r\n// header\r\nx: integer;\r\nf: function void () = {\r\n\tprint x;\r\n}\r\n");
        auto pos = f.position("x;"); pos.offset = 0;
        check(f.resolved.symbol_at(pos) == f.symbol("x").id, "query incorrectly relies on offset");
        check(f.resolved.table.scope_at({"test.bminor", 1, 1, 0}) == 0, "leading whitespace excluded");
        check(f.symbol("x").references[0].span.begin.line == 5 && f.symbol("x").references[0].span.begin.column == 8, "CRLF/tab source position");
    });
    test("resolution leaves the parser AST and semantic type annotations unchanged", [] {
        Fixture f("f: function integer () = { missing(); return true; }");
        check(f.parsed.diagnostics.empty(), "parser unexpectedly performed semantics");
        const auto& body = *f.parsed.root->children[0]->children[2];
        check(!body.children[1]->children[0]->type_annotation, "resolver performed type checking");
        auto again = resolve(*f.parsed.root);
        check(again.diagnostics.size() == f.resolved.diagnostics.size(), "resolver retained state between runs");
    });
    test("malformed inputs and mutations produce bounded, queryable results", [] {
        std::mt19937 random(75431);
        const std::string alphabet = "abc012:;(){}[],=+-*/!&|\"' \n@";
        for (int i = 0; i < 300; ++i) {
            std::string text;
            for (int j = 0; j < 160; ++j) text += alphabet[random() % alphabet.size()];
            Fixture f(text);
            check(!f.resolved.table.scopes().empty(), "missing root scope");
        }
        const std::string seed = "x: integer; f: function integer (p: integer) = { { y: integer = p; print y; } return x; }";
        for (std::size_t i = 0; i < seed.size(); ++i) {
            for (const std::string replacement : {"", "}", ";", "@"}) {
                auto text = seed;
                text.replace(i, 1, replacement);
                Fixture f(text);
                for (const auto& [node, id] : f.resolved.bindings) {
                    check(node->kind == NodeKind::Identifier && id < f.resolved.table.symbols().size(), "invalid binding");
                    check(f.resolved.symbol_at(node->span.begin) == id, "binding/query disagreement");
                }
            }
        }
    });


    test("declaration snapshots select only signatures visible at the call site", [] {
        Fixture f("f: function integer (x: integer); a: function void () = { f(1); } f: function integer (y: boolean); b: function void () = { f(true); }");
        const auto id = f.symbol("f").id;
        const auto* first = f.resolved.table.declaration_at(id, f.position("f(1)"));
        const auto* second = f.resolved.table.declaration_at(id, f.position("f(true)"));
        check(first && second && first != second, "declaration snapshots missing");
        check(first->signature->parameter_types[0].spelling == "integer" &&
              second->signature->parameter_types[0].spelling == "boolean", "later signature leaked backwards");
    });
    test("local prototypes stay inside their declaring block", [] {
        Fixture f("main: function void () = { { ext: function void (p: integer); ext(1); } ext(2); }");
        check(f.count(ResolutionCode::UndefinedSymbol) == 1, "local prototype escaped block");
        check(f.symbol("ext").references.size() == 1, "valid local call missing");
    });
    test("parameter names in array bounds obey left-to-right scope", [] {
        Fixture f("f: function void (n: integer, a: array [n] integer, b: array [later] integer, later: integer) = { print a, b; }");
        f.valid_parse();
        check(f.count(ResolutionCode::UndefinedSymbol) == 1, "future parameter visible too soon");
        check(f.symbol("n").references.size() == 1 && f.symbol("later").references.empty(), "parameter bound binding");
    });
    test("array element writes do not disguise an unread array", [] {
        Fixture f("f: function void (i: integer) = { a: array [2] integer; a[i] = 1; }");
        check(f.count(ResolutionCode::UnusedVariable) == 1 && !f.symbol("a").is_used, "array write counted as read");
        check(f.symbol("i").is_used, "index expression not read");
    });
    test("unresolved identifiers and rejected declarations have no hover binding", [] {
        Fixture f("x: integer; x: boolean; f: function void () = { print missing; }");
        check(!f.resolved.symbol_at(f.position("x:", 1)), "duplicate name falsely points to original");
        check(!f.resolved.symbol_at(f.position("missing")), "undefined name falsely bound");
    });
    test("symbol IDs survive growth and resolution is deterministic", [] {
        std::string source;
        for (int i = 0; i < 1000; ++i) source += "x" + std::to_string(i) + ": integer;\n";
        source += "main: function integer () = { return x0 + x999; }";
        Fixture f(source);
        auto second = resolve(*f.parsed.root);
        check(f.symbol("x0").references.size() == 1 && f.symbol("x999").references.size() == 1, "IDs invalidated by storage growth");
        check(second.table.symbols().size() == f.resolved.table.symbols().size() &&
              second.diagnostics.size() == f.resolved.diagnostics.size(), "nondeterministic result sizes");
        for (std::size_t i = 0; i < second.diagnostics.size(); ++i)
            check(second.diagnostics[i].message == f.resolved.diagnostics[i].message &&
                  second.diagnostics[i].span.begin.offset == f.resolved.diagnostics[i].span.begin.offset,
                  "nondeterministic diagnostic ordering");
    });

    test("EOF recovery retains nested scopes and parameters", [] {
        Fixture f("f: function void (p: integer) = { outer: integer; { inner: boolean; print p;\n");
        check(!f.parsed.diagnostics.empty(), "missing braces accepted silently");
        const auto eof = f.lexed.tokens.back().span.begin;
        auto visible = f.resolved.table.visible_symbols(eof);
        for (const auto& name : {"p", "outer", "inner"}) {
            check(std::any_of(visible.begin(), visible.end(), [&](SymbolId id) {
                return f.resolved.table.symbol(id).name == name;
            }), std::string("lost recovered symbol: ") + name);
        }
        Fixture closed("f: function void (p: integer) = { local: integer; }");
        check(closed.resolved.table.visible_symbols(closed.lexed.tokens.back().span.begin).size() == 1,
              "closed function leaks locals at EOF");
    });
    std::cout << cases - failures << '/' << cases << " symbol tests passed\n";
    return failures ? 1 : 0;
}
