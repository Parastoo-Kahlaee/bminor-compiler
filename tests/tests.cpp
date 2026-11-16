#include "bminor/source.hpp"
#include "bminor/token.hpp"

#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace bminor;

namespace {

void check(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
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

    std::cout << cases - failures << '/' << cases << " tests passed\n";
    return failures == 0 ? 0 : 1;
}
