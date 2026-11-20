# B-Minor compiler · Phase 1

A C++17 lexer, parser, and syntax highlighter for [textbook B-Minor](https://dthain.github.io/books/compiler/chapterB.pdf). The front end produces a source-located AST and renders source as ANSI terminal text or standalone HTML. Type checking, name resolution, and code generation are outside Phase 1.

## Build and run

Requires GNU Make and a C++17 compiler. The executable is `build/bminor`.

```sh
make
make test
make sanitize
./build/bminor examples/all_features.bminor
./build/bminor --format html examples/all_features.bminor -o build/example.html
./build/bminor --tokens examples/all_features.bminor
./build/bminor --ast examples/name_roles.bminor
./build/bminor --check examples/all_features.bminor
./build/bminor --ast examples/errors.bminor
```

The [feature example](examples/all_features.bminor) exercises valid syntax, the [name example](examples/name_roles.bminor) shows function and variable colors, and the [error example](examples/errors.bminor) reports multiple errors while producing a partial AST. Exit codes are `0` for success, `1` for source errors, and `2` for command or file errors. Diagnostics go to standard error. `-` reads standard input and `-o FILE` writes output to a file. The test suite covers valid and invalid source, including 400 generated malformed inputs.

`--tokens` runs only the lexer; the other modes also run the parser. Build files can be placed in a relative or absolute directory with `BUILD`, for example:

```sh
make BUILD=/tmp/bminor-phase1 all test
/tmp/bminor-phase1/bminor --check examples/all_features.bminor
```

GitHub Actions checks GCC and Clang builds, the examples, absolute build directories, and address/undefined-behavior sanitizers.

## Lexical rules

`LETTER` is `[A-Za-z_]` and `DIGIT` is `[0-9]`.

| Token | Rule |
| --- | --- |
| Identifier | `LETTER (LETTER \| DIGIT)*`, up to 256 characters |
| Keyword | `array boolean char else for function if integer print return string void while` |
| Boolean literal | `true` or `false` |
| Integer literal | `DIGIT+`. The parser handles unary minus, so `x-2` is a subtraction. |
| String literal | Double quotes enclosing 0–256 string units |
| Character literal | Single quotes enclosing one character unit |
| Operator | `+ - * / % ^ ! ++ -- < <= > >= == != && \|\| =` |
| Delimiter | `( ) [ ] { } , ; :` |
| Whitespace | `[ \t\r\n]+` |
| Line comment | `//` followed by any number of bytes other than CR or LF |
| Block comment | `/*` through the first `*/` |
| Invalid | An unrecognized character or a malformed or overlong lexeme |
| End | A zero-length token at the end of input |

A literal unit is an unescaped ASCII character other than its closing quote, backslash, CR, LF, or NUL, or a backslash followed by any ASCII character other than CR, LF, or NUL. An escape counts as one unit. The lexer keeps the original spelling.

The scanner consumes the full word before looking up reserved spellings, so `returnValue` is one identifier. It consumes the longest digit sequence, checks two-character operators before one-character operators, and recognizes comments before `/`. Each token keeps its exact lexeme, filename, and half-open source span with byte offsets and one-based line and column. CRLF counts as one line break.

Unknown characters and malformed lexemes produce `Invalid` tokens and positioned diagnostics. Scanning resumes after the invalid token. An unclosed quote ends at the next line break or EOF, and an unclosed block comment extends to EOF.

## Parser and output

[`docs/grammar.ebnf`](docs/grammar.ebnf) specifies the accepted syntax, including declarations, statements, and expression precedence. The parser in [`src/parser.cpp`](src/parser.cpp) implements those rules with handwritten recursive descent. `while` is reserved and has no statement production.

The grammar has no left recursion. Repeated infix operators and access suffixes use loops. Assignment and exponentiation recurse after consuming an operator and associate to the right. Comparisons share one precedence level, and unary operators bind more tightly than exponentiation.

At a statement boundary, an identifier followed by `:` starts a declaration. An initializer begins with `{` for a list or with an expression-start token. Closing delimiters distinguish absent forms, for example `)` for an empty parameter or argument list and `;` or `)` for omitted `for` clauses. The optional `else` conflicts with the FOLLOW set of a nested statement, so it binds to the nearest unmatched `if`.

AST nodes store their kind, source span, children, and nullable type annotation. Panic-mode recovery reports the offending token and resumes at a semicolon, closing brace, declaration, or statement boundary. Tracking nested braces prevents an initializer's closing brace from ending an enclosing block.

For malformed `if` and `for` headers, recovery tracks parentheses instead of treating header fragments as standalone statements. A missing opening parenthesis is counted virtually so nested calls cannot prematurely end recovery. When the body boundary is identifiable, it discards the damaged control statement and retains an `ErrorStmt` spanning it. Errors within an unbraced body retain an error placeholder inside its owning control statement. Recovery preserves `else` for the nearest unmatched `if`, while blocks keep ownership of their closing braces. Independent errors in a body are still reported.

The highlighter uses token kinds for literals, keywords, and comments, and AST roles to color function declarations and calls separately from variables. Both renderers use the same palette. HTML embeds its CSS and marks raw NUL as `␀` so the browser displays it.

## Parser resource limits

The EBNF describes language syntax. The implementation also bounds recursive work to protect parsing, AST traversal, and tree destruction:

- At most 256 active guarded parser calls. A nested source construct can use several calls, so this does not mean 256 nested parentheses are accepted.
- At most 256 links in each infix, access, or postfix chain loop.
- An AST height of at most 256 nodes along a path, including declaration and program nodes.

These limits are separate from the language's identifier and string length rules. A grammatically valid but oversized construct can therefore be rejected. For example, a global integer initializer containing 255 `1` terms joined by `+` reaches the AST-height limit, while 254 terms fit. More enclosing constructs can leave less room for the expression.

Exceeding a limit produces a positioned parser diagnostic such as `AST nesting limit exceeded` or `parser nesting limit exceeded`, returns exit code `1`, and uses panic-mode recovery to continue where possible. A partial AST and highlighted output remain available; an incomplete or oversized construct can be discarded.

## Phase 1 version

The `phase1-final` tag identifies the final Phase 1 snapshot. Continue later phases in this repository so the development history stays intact.
