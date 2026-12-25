#include "bminor/lexer.hpp"
#include "bminor/parser.hpp"
#include "bminor/symbol.hpp"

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
    std::cout << cases - failures << '/' << cases << " symbol tests passed\n";
    return failures ? 1 : 0;
}
