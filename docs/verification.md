# Verification and examination plan

These are planned checks. No compiler implementation exists in this repository yet, so none of the following is reported as passing.

## Build and portability

Use a documented C++ standard and a reproducible build command with standard tools. Keep generated files out of source control. Compile with useful warnings. When available, a second compiler and address/undefined-behavior sanitizers can expose portability and memory errors; these are recommended checks, not handout requirements.

The verification executable should also be C++ if it forms part of the delivered project. The handout requires all core code in C++ and does not require a web framework, parser generator, JavaScript, or external package.

## Acceptance matrix

| Area | Test inputs | What to verify |
| --- | --- | --- |
| Token kinds | Every keyword, operator, delimiter, literal, comment, and whitespace form in the course specification | Exact kind and lexeme; no omitted categories |
| Longest match | Multi-character operators next to shorter ones; comment opener versus slash; keyword-prefix identifiers | Single correct token for the longest accepted spelling |
| Source positions | Several lines, indentation, tabs, comments, escaped characters, EOF, LF and CRLF | Filename and documented line/column convention |
| Lexical errors | Unknown characters, bad escapes, malformed character literal, unterminated string, unterminated block comment | Useful location, continued scanning where possible, no crash or stall |
| Expressions | Every precedence boundary and associativity case from the course grammar; grouping, calls, indexing if supported | AST shape, not just parser success |
| Declarations/statements | Every grammar alternative, empty and non-empty optional forms | Accepted valid forms and rejected near misses |
| AST metadata | Representative leaf and internal nodes | First-token position and nullable type field on every node |
| Recovery | Multiple errors in different constructs followed by valid source | Multiple diagnostics and surviving later AST nodes |
| Recovery progress | Stray closing brace, repeated semicolons, unexpected EOF, truncated constructs | Finishes without repeatedly reporting the same unchanged token |
| AST highlighting | Function declarations and calls versus variables, including repeated spellings | Correct syntax-based function role, default variable role |
| Color and style | One sample covering every page 14 row | Bold blue, cyan, default, gold, orange, warm green, gray, italic comments, red underline |
| Source preservation | Tabs, blank lines, comments, no trailing newline, special punctuation | ANSI-stripped output equals source; HTML text matches documented normalization |
| HTML escaping | Source containing `&`, `<`, `>`, quotes, and HTML-like text | Visible source stays intact and creates no accidental markup |
| Malformed-input rendering | Lexical and syntax errors with valid regions afterwards | Errors remain visible and later code still receives useful formatting |
| CLI and files | Missing input, unreadable input, unwritable output, empty input | Clear failure behavior and no accidental overwrite of the input |

Keep expected results independent of the implementation. For example, inspect expression-tree shape directly rather than accepting any tree the parser happens to produce. Use timeouts for malformed-input checks so an infinite recovery loop fails visibly.

## Evidence to keep with the completed project

- The actual build and test commands and their results at a named commit.
- Representative valid and invalid B-Minor sources tied to the course specification.
- A readable AST example, including positions and unfilled type annotations.
- A standalone HTML output and an ANSI demonstration of the required palette.
- A requirements-to-tests map and a list of unresolved limitations.
- The genuine Git history with the phase 1 final revision identifiable.

## Oral examination preparation

Page 18 says the student must explain the architecture, the main algorithms, selected code without advance preparation, and the reasons for data-structure and algorithm choices. The student must also be able to make a small requested change live.

Practice on the implementation actually written:

1. Trace a short source file through characters, tokens, parser decisions, AST nodes, and colored output.
2. Explain longest match and show why a keyword prefix does not split an identifier.
3. Explain expression precedence and associativity using an actual AST.
4. Locate the source-position and nullable type fields on several node kinds.
5. Trigger lexical and syntax errors, show how recovery advances, and identify valid code preserved afterwards.
6. Show which AST code distinguishes function names from ordinary identifiers.
7. Explain why type checking and symbol tables are deferred to later phases.
8. Make a small change such as altering a palette value, improving a diagnostic, or adjusting a rule supported by the language definition, then rerun relevant checks.

Understanding a reference implementation does not itself satisfy the handout's individual-work and AI restrictions. Clarify any exception with the course staff before treating generated material as submission work.
