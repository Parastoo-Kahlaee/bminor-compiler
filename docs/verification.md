# Verification and examination preparation

## Results

The Phase 1 checks include local builds with GCC 14.2.0 and browser checks with Chromium 156.0.8078.79. The GitHub Actions workflow runs GCC, Clang, and sanitizer jobs.

| Check | Result |
| --- | --- |
| C++ build with `-Wall -Wextra -Wpedantic` | Passed without warnings |
| `make test` | 24/24 cases passed |
| `make sanitize` | 24/24 cases passed with address and undefined-behavior sanitizers |
| Deterministic malformed-input sweep inside the suite | 400 inputs completed |

[GitHub Actions results](https://github.com/Parastoo-Kahlaee/bminor-compiler/actions/workflows/phase1.yml).

The C++ tests and CI workflow are checked into this repository. The CLI examples and checks in Chromium can be run separately from `make test`.

## What the checks establish

| Area | Verified behavior |
| --- | --- |
| Lexer | Keyword priority, full identifier matching, maximal-munch operators, exact lexemes, source reconstruction, comments, and EOF |
| Locations | Filename, byte-based columns, tab handling, LF/CRLF/lone CR tracking |
| Literals/errors | Raw escape spelling, textbook escape acceptance, empty strings, length limits, malformed characters, unterminated strings/comments, non-ASCII unknown characters, embedded NUL, and continued scanning |
| Expressions | Left-associative subtraction, multiplicative/logical precedence, right-associative assignment/power, unary precedence, grouping, calls, indexes, and postfix shape |
| Grammar | Prototypes/definitions, parameters, arrays, nested initializers, declarations, if/else, for, print, return, empty statements, and rejected extensions |
| AST | Metadata on leaves/internal nodes, first-token positions, ownership, and unset type annotations |
| Recovery | Multiple errors, later valid declarations/statements, missing semicolons and types, initializer versus block braces, stray braces, deep expressions, long chains, and total AST depth |
| Highlighting | Same-spelling function/variable roles from AST positions, all lexical categories, and error precedence |
| ANSI | Exact source bytes after removing formatting; required bold/italic/underline sequences |
| HTML | Escaped source/filename, embedded palette, no external assets or scripts, source text fidelity, visible NUL markers, and computed styles |
| CLI | Modes, stdin/stdout, exit codes, output files, malformed options, missing input, directory input, unwritable output, and input-overwrite/symlink protection |

Recovery is best-effort: an incomplete construct may be discarded while later complete constructs survive. The tests provide evidence for the cases above, not a proof that every possible malformed source can be repaired. The parser reports resource limits for oversized trees/nesting instead of attempting unbounded recursion.

## Reproduce the checked-in checks

```sh
make
make test
make sanitize
./build/bminor --check examples/all_features.bminor
./build/bminor --check examples/name_roles.bminor
./build/bminor --format html examples/all_features.bminor -o build/example.html
./build/bminor --ast examples/errors.bminor
```

The last command deliberately returns 1 and prints diagnostics to standard error while writing a recovered AST to standard output. Open `build/example.html` in a browser to inspect the colors. Generate HTML from `examples/errors.bminor` to inspect error underlines; that command also returns 1 while producing its output file.

## Oral examination preparation

Page 18 requires explaining the architecture, algorithms, selected code, and design choices, plus making a small live change. Read and practice on this implementation rather than memorizing commit messages.

1. Trace a short file through characters, tokens, parser decisions, AST nodes, and colored output. Start at `main.cpp`, then follow the library calls.
2. In `lexer.cpp`, explain why `returnValue` is not split and why `<=` is one token. Show exactly where the cursor advances after an error.
3. In `parser.cpp`, draw the trees for `a-b-c*d`, `a=b=2`, and `-2^2`. Explain the associativity and the chosen B-Minor baseline.
4. In `ast.hpp`, identify source spans, unique child ownership, the cached height used for resource limits, and the optional type field. Explain why the latter remains null.
5. Run the invalid example, locate each diagnostic, and point out `synchronize` and its closing-brace ownership rule. Show surviving `print`, `return`, and `after` nodes in the recovered AST.
6. In `highlight.cpp`, trace `FuncDecl` and `CallExpr` roles. Show why local `foo` and string text containing `foo()` do not become function-colored.
7. Explain HTML escaping and demonstrate that source resembling a tag remains source text. Explain why the output needs no JavaScript.
8. Make a small change, such as changing a palette value, improving a diagnostic, or adjusting a rule consistent with the language definition. Rebuild and run relevant checks.

Before presentation, confirm that the examiner can access the private repository and practice the code walkthrough and live modification.
