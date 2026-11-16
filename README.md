# B-Minor compiler — phase 1

A C++17 lexer, recursive-descent parser, and AST-aware syntax highlighter for B-Minor. The program reads source code and produces ANSI terminal output or standalone HTML. It also exposes tokens, the syntax tree, and lexical/syntax diagnostics for inspection.

The language baseline is [Douglas Thain's textbook B-Minor](https://dthain.github.io/books/compiler/chapterB.pdf), as requested. See [language choices](docs/language.md) for the exact dialect and phase boundary. Type checking, symbol resolution, program analysis, and code generation belong to later phases.

## Build and test

Requirements: a C++17 compiler and GNU Make. No third-party C++ libraries, parser generators, JavaScript runtime, or network access are needed to build or run the project.

```sh
make
make test
```

The executable is `build/bminor`. On systems with GCC/Clang sanitizers available:

```sh
make sanitize
```

GitHub Actions builds and tests with GCC and Clang and runs address/undefined-behavior checks. The C++ suite contains 22 cases, including a deterministic sweep of 400 malformed inputs.

## Run

```sh
# Highlight in a terminal with true-color support.
./build/bminor examples/all_features.bminor

# Generate one HTML file, then open it in a browser.
./build/bminor --format html examples/all_features.bminor -o build/example.html

# Inspect every token, including comments and whitespace.
./build/bminor --tokens examples/all_features.bminor

# Inspect AST kinds, source positions, and nullable type fields.
./build/bminor --ast examples/name_roles.bminor

# Check syntax without rendering.
./build/bminor --check examples/all_features.bminor

# Display the recovered tree and diagnostics for deliberately invalid source.
./build/bminor --ast examples/errors.bminor
```

`--help` lists all options. Use `-` as the input filename for standard input. Output goes to standard output unless `-o FILE` is supplied; `-o -` also selects standard output. Diagnostics always go to standard error. The program refuses to overwrite its input, including through an existing symlink or hard link.

Exit codes are **0** for successful analysis, **1** for lexical/syntax errors, and **2** for command or file errors. On source errors, ANSI/HTML/AST modes still produce useful output from the recovered input. `--tokens` runs only the lexer; other modes run both stages.

## Examples

| File | Purpose |
| --- | --- |
| [all_features.bminor](examples/all_features.bminor) | Arrays, prototypes, recursion, parameters, statements, operators, literals, and all ordinary color categories |
| [name_roles.bminor](examples/name_roles.bminor) | Same-spelling function names and local variables; AST roles control the colors |
| [errors.bminor](examples/errors.bminor) | Multiple lexical/syntax errors and valid constructs that survive recovery; expected exit code 1 |

HTML uses embedded CSS and needs no JavaScript or external assets. Both outputs follow the handout's palette, including bold blue keywords, cyan types, gold function names, orange numbers/booleans, warm green text, italic gray comments, and red-underlined errors. Source indentation, comments, and line endings are retained.

## Design and examination notes

- [Requirements and grading map](docs/requirements.md)
- [Formal lexical rules](docs/lexical-design.md)
- [Complete EBNF grammar](docs/grammar.ebnf)
- [Parser strategy, FIRST/FOLLOW decisions, AST, and recovery](docs/parser-design.md)
- [Highlighting and output rules](docs/highlighting.md)
- [Verification results and examination preparation](docs/verification.md)
- [Development history](docs/development.md)
- [EBNF appendix notes](docs/appendix-notes.md)

The implementation is split across `include/bminor/` and `src/`: source locations/diagnostics, token definitions, lexer, AST, parser, highlighting roles, ANSI/HTML renderers, and the CLI. Tests are in `tests/tests.cpp`.

This private repository is intended to continue through all three phases. The phase 1 handoff is tagged `phase1-final`. Examiner access must be arranged with the examiner's GitHub username before presentation.
