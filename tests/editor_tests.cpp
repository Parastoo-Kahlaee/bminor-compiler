#include "bminor/editor.hpp"
#include "bminor/lexer.hpp"
#include "bminor/parser.hpp"

#include <algorithm>
#include <functional>
#include <iostream>
#include <random>
#include <stdexcept>

using namespace bminor;
namespace {
int failures = 0;
int cases = 0;
void check(bool value, const std::string& message) {
    if (!value) throw std::runtime_error(message);
}
void test(const char* name, const std::function<void()>& body) {
    ++cases;
    try { body(); std::cout << "PASS " << name << '\n'; }
    catch (const std::exception& e) { ++failures; std::cerr << "FAIL " << name << ": " << e.what() << '\n'; }
}
struct Fixture {
    SourceFile source;
    Location cursor;
    LexResult lexed;
    ParseResult parsed;
    ResolutionResult resolution;
    TypeCheckResult types;
    explicit Fixture(std::string text) : source{"editor.bminor", std::move(text)},
        resolution(prepare()) { types = check_types(*parsed.root, resolution); }
    ResolutionResult prepare() {
        const auto offset = source.text.find('|');
        check(offset != std::string::npos, "missing cursor marker");
        source.text.erase(offset, 1);
        lexed = Lexer(source).scan();
        for (std::size_t line = 1, column = 1, i = 0;;) {
            if (i == offset) { cursor = cursor_location(source, line, column); break; }
            const auto c = source.text[i++];
            if (c == '\r' || c == '\n') {
                if (c == '\r' && i < source.text.size() && source.text[i] == '\n') ++i;
                ++line; column = 1;
            } else ++column;
        }
        parsed = Parser(lexed.tokens).parse();
        return resolve(*parsed.root);
    }
    CompletionResult completion() const { return complete(source, lexed.tokens, resolution, types, cursor); }
    std::optional<Hover> info() const { return hover(resolution, types, cursor); }
};
bool has(const CompletionResult& result, const std::string& name) {
    return std::any_of(result.items.begin(), result.items.end(), [&](const Completion& item) { return item.name == name; });
}
}
int main() {
    test("partial identifier at EOF retains local and parameter scope", [] {
        Fixture f("global: integer; f: function void (parameter: integer) = { part: integer; par|");
        const auto r = f.completion();
        check(has(r, "part") && has(r, "parameter") && !has(r, "global"), "prefix or recovered scope lost");
        check(r.prefix == "par" && r.replacement.end.offset == f.source.text.size(), "replacement range");
    });
    test("shadowing hides the outer binding and sibling locals stay hidden", [] {
        Fixture f("x: integer; f: function void () = { { hidden: integer; } x: boolean = true; print |x; }");
        auto r = f.completion();
        check(!has(r, "hidden"), "sibling leaked");
        auto x = std::find_if(r.items.begin(), r.items.end(), [](const Completion& c) { return c.name == "x"; });
        check(x != r.items.end() && x->type == "boolean", "wrong shadow binding");
        const auto h = f.info();
        check(h && h->symbol == *x->symbol && h->type == "boolean", "hover/completion identity mismatch");
    });
    test("declarations after the cursor are not visible", [] {
        Fixture f("before: integer; f: function void () = { print |before; later: boolean; } future: integer;");
        const auto r = f.completion();
        check(has(r, "before") && !has(r, "later") && !has(r, "future"), "visibility point ignored");
    });
    test("type names respect scalar returns and array element grammar", [] {
        Fixture scalar("f: function vo|");
        auto r = scalar.completion();
        check(r.context == "type" && r.items.size() == 1 && has(r, "void"), "return type context");
        Fixture ordinary("x: |");
        r = ordinary.completion();
        check(has(r, "integer") && has(r, "array") && has(r, "function") && !has(r, "void"), "declaration types");
        Fixture array("x: array [2] bo|");
        check(has(array.completion(), "boolean"), "array element type context");
        Fixture index("a: array [2] integer; f: function void () = { print a[0] |; }");
        check(index.completion().context != "type", "index confused with array type");
    });
    test("real parameter types rank compatible values first in unfinished calls", [] {
        Fixture f("z: boolean; a: integer; use: function void (b: boolean); f: function void () = { use(|");
        const auto r = f.completion();
        check(r.context == "argument" && to_string(r.expected_type) == "boolean", "expected parameter missing");
        check(r.items.front().name == "z" && r.items.front().matches_expected && has(r, "a"), "type ranking");
    });
    test("nested calls and commas in indices do not change the outer argument", [] {
        Fixture f("s: string; n: integer; inner: function integer (x: integer); outer: function void (a: integer, b: string); f: function void () = { outer(inner(n), |");
        check(to_string(f.completion().expected_type) == "string", "nested argument counting");
        Fixture nested("s: string; n: integer; inner: function integer (x: integer); outer: function void (a: string); f: function void () = { outer(inner(|");
        check(to_string(nested.completion().expected_type) == "integer", "innermost call type");
    });
    test("array and function parameters use structural compatibility", [] {
        Fixture f("a: array [3] integer; b: boolean; use: function void (x: array [] integer); f: function void () = { use(|");
        const auto r = f.completion();
        check(r.items.front().name == "a" && r.items.front().matches_expected, "array parameter ranking");
        Fixture callback("cb: function integer (x: integer); other: function boolean (); use: function void (x: function integer (n: integer)); f: function void () = { use(|");
        check(callback.completion().items.front().name == "cb", "function parameter ranking");
    });
    test("hover uses exact references and the visible prototype signature", [] {
        Fixture f("use: function integer (x: integer); f: function void () = { print |use(1); } use: function boolean (x: boolean);");
        auto h = f.info();
        check(h && h->signature && h->type.find("integer") != std::string::npos && h->declaration.column == 1,
              "hover used later signature");
        Fixture declaration("use: function integer (); |use: function boolean ();");
        h = declaration.info();
        check(h && h->type.find("boolean") != std::string::npos && h->declaration.column > 1, "declaration hover");
        Fixture unknown("f: function void () = { print |missing; }");
        check(!unknown.info(), "unresolved hover guessed by spelling");
        Fixture punctuation("x: integer; f: function void () = { print x|; }");
        check(!punctuation.info(), "half-open hover includes punctuation");
    });
    test("comments and literals suppress completion", [] {
        for (const auto& text : {"x: integer; // x|", "x: integer; /* x|", "x: string = \"x|\";"}) {
            Fixture f(text);
            check(f.completion().context == "none" && f.completion().items.empty(), "completion in trivia/literal");
        }
    });
    test("cursor validation follows CRLF and tab byte columns", [] {
        SourceFile source{"file", "x\r\n\tz\r"};
        check(cursor_location(source, 2, 2).offset == 4, "CRLF/tab offset");
        check(cursor_location(source, 3, 1).offset == 6, "CR EOF");
        for (const auto& pair : {std::pair<std::size_t, std::size_t>{0, 1}, {1, 3}, {4, 1}}) {
            bool rejected = false;
            try { cursor_location(source, pair.first, pair.second); }
            catch (const std::invalid_argument&) { rejected = true; }
            check(rejected, "invalid coordinate accepted");
        }
    });
    test("completion respects comment and literal insertion boundaries", [] {
        for (const auto& ending : {"", "\n", "\r", "\r\n"}) {
            Fixture line(std::string("x: integer; // x|") + ending);
            check(line.completion().context == "none", "line-comment end offers symbols");
            Fixture literal(std::string("x: integer; s: string = \"unfinished|") + ending);
            check(literal.completion().context == "none", "unterminated literal end offers symbols");
        }
        Fixture after_comment("x: integer; /* closed */|\n");
        check(has(after_comment.completion(), "x"), "closed comment suppresses following insertion");
        Fixture after_line("x: integer; // comment\n|");
        check(has(after_line.completion(), "x"), "line comment leaks into next line");
        Fixture invalid_closed("x: integer; f: function void () = { print 'ab'|");
        check(invalid_closed.completion().context != "none", "closed invalid literal treated as unfinished");
        Fixture escaped("x: integer; f: function void () = { print \"escaped \\\"|");
        check(escaped.completion().context == "none", "escaped quote mistaken for literal end");
    });
    test("closing a recovered block discards its unfinished call context", [] {
        Fixture f("use: function void (b: boolean); f: function void () = { use( } |");
        check(!f.completion().expected_type, "unfinished call leaks beyond closing brace");
        Fixture nested("outer: function void (s: string); use: function void (b: boolean); f: function void () = { outer(use[) , |");
        check(!nested.completion().expected_type, "mismatched nested delimiter retains stale parameter");
    });
    test("ranking is deterministic and replaces the whole identifier", [] {
        Fixture f("aa: integer; ab: integer; f: function void () = { print a|b; }");
        const auto a = f.completion(), b = f.completion();
        check(a.items.size() == 2 && a.items[0].name == "aa" && a.items[1].name == "ab", "alphabetical tie break");
        check(a.items[0].name == b.items[0].name && a.replacement.end.offset - a.replacement.begin.offset == 2,
              "unstable result or suffix not replaced");
    });
    test("damaged input keeps editor queries bounded and bindings consistent", [] {
        const std::string base = "x: integer; use: function void (b: boolean); f: function void (p: integer) = { local: boolean = true; { use(local); } print p; }\n";
        const std::string edits = "abc:;()[]{}\n\t\"'/*=, ";
        std::mt19937 random(20261229);
        for (int n = 0; n < 160; ++n) {
            auto text = base;
            const auto cut = random() % text.size();
            if (n % 3 == 0) text.resize(cut);
            else if (n % 3 == 1) text.erase(cut, 1);
            else text[cut] = edits[random() % edits.size()];
            text.insert(random() % (text.size() + 1), "|");
            Fixture f(text);
            const auto r = f.completion();
            check(r.replacement.begin.offset <= f.cursor.offset &&
                  r.replacement.end.offset >= f.cursor.offset &&
                  r.replacement.end.offset <= f.source.text.size(), "replacement escapes source/cursor");
            const auto visible = f.resolution.table.visible_symbols(f.cursor);
            for (const auto& item : r.items) if (item.symbol) {
                check(std::find(visible.begin(), visible.end(), *item.symbol) != visible.end(), "nonvisible candidate");
                check(f.resolution.table.symbol(*item.symbol).name == item.name, "candidate identity changed");
            }
            const auto h = f.info();
            if (h) check(f.resolution.symbol_at(f.cursor) == h->symbol, "hover guessed a different binding");
        }
    });
    std::cout << cases - failures << '/' << cases << " editor tests passed\n";
    return failures ? 1 : 0;
}
