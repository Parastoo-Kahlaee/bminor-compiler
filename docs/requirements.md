# Phase 1 requirements

## Scope

The introduction on pages 2–6 describes the whole three-phase project. The phase 1 specification begins on page 7. Phase 1 includes a lexer, a basic parser, a documented grammar, an AST, recovery from lexical and syntax errors, and an AST-aware syntax highlighter for B-Minor.

All core components must be written in C++ and compile and run using standard C++ tools and libraries (pages 4 and 17). A handwritten lexer and recursive-descent parser are possible choices, not prescribed algorithms.

Do not add semantic analysis, name binding, scope resolution, type checking, IntelliSense, call graphs, control-flow graphs, data-flow analysis, navigation, or refactoring to phase 1. The AST must reserve a type-annotation field for later work, but that field may remain null (page 12).

## Deliverables and acceptance evidence

| Area | Handout | Required behavior or artifact | Evidence to collect |
| --- | --- | --- | --- |
| Formal lexical rules | 7–9 | Document every B-Minor token category using regular expressions or formal rules; explain longest match and keyword priority | Complete token specification linked to lexer tests |
| Lexer | 8–9 | Produce token type, exact lexeme, filename, line, and column; handle whitespace, comments, literals, and escapes | Token dumps with expected kinds, text, and positions |
| Lexical recovery | 9 | Emit `INVALID` for each unknown character, record its position, skip it, and continue; report unterminated strings and block comments | Inputs with errors followed by recognizable valid tokens |
| Language grammar | 10–11 | Supply a complete B-Minor BNF or EBNF grammar matching the processed language | Grammar document checked against the course language definition |
| Parser strategy | 10–11 | Document LL or LR strategy and why the grammar is compatible; for LL, inspect left recursion and FIRST/FOLLOW conflicts | Strategy notes and grammar analysis |
| AST | 12 | Literals and identifiers as leaves; internal nodes for language constructs; every node has a starting source location and a type-annotation field | Tree inspection including location and unset type fields |
| Syntax recovery | 13 | Use panic mode at synchronization points such as semicolon, closing brace, `if`, or `return`; report errors and continue | Several independent errors in one file followed by surviving declarations/statements |
| Highlighting | 13–14 | Apply the suggested categories and examine AST node roles, especially function names versus variable identifiers | Parsed declarations and calls visibly differ from variables |
| Source fidelity | 14 | Render the original source accurately with color applied around tokens | Removing formatting recovers the source, including whitespace and comments |
| Output | 14–15 | ANSI terminal and/or standalone HTML/CSS with a `pre` block; HTML works without JavaScript | Terminal demonstration and a file opened in a modern browser |
| Modularity and tests | 15–16 | Readable modular code, clear naming, documented decisions, and sufficient valid and invalid cases | Build instructions, automated checks, representative examples |
| Version control | 17–18 | One continuing repository; private access available to the examiner; regular descriptive commits; minimum 10 meaningful commits for phase 1 | Actual commit history and a verified private remote |
| Examination | 18 | Explain architecture and algorithms, explain selected code, justify choices, and make a small live change | Personal rehearsal using the finished implementation |

## Suggested grading rubric

The handout introduces these weights as a proposed rubric. Together they total 100 points.

| Area | Points |
| --- | ---: |
| Lexer correctness | 20 |
| Formal token definitions and lexical documentation | 10 |
| B-Minor grammar and parser | 25 |
| AST design and generation | 15 |
| Error handling and recovery | 10 |
| Syntax highlighting | 10 |
| Output format | 5 |
| Implementation quality and documentation | 5 |
| Total | 100 |

Crashing on invalid input or hard-coding a few examples can lose credit for the affected component (page 16).

## Resolved choices and remaining presentation tasks

- The user selected baseline textbook B-Minor and stated that the professor waived the handout's restriction on AI assistance. [language.md](language.md) records that scope and the exact reference. The separate EBNF appendix and the handout's C example are not treated as B-Minor specifications.
- Both ANSI and standalone HTML are implemented, covering the broader output-format reading of the rubric.
- Integer signs are operators, with unary minus parsed separately. Literal rules and concrete palette values are documented in the lexical and highlighting notes.
- No deadline or exact interval between commits is stated in these PDFs. Actual development commits were recorded as work was completed, without invented dates or work sessions.
- Examiner access requires the examiner's GitHub username. No invitation has been sent.

## Completion checklist

- [x] Read both PDFs and inspect the image-based token and color tables.
- [x] Separate phase 1 from later semantic/program-analysis work.
- [x] Record the user's clarification about AI assistance and language baseline.
- [x] Verify the private GitHub repository and push the development history.
- [x] Implement all documented lexical categories and recovery in C++.
- [x] Supply a complete EBNF grammar and document predictive decisions/conflicts.
- [x] Implement the parser, source-located AST, nullable type fields, and panic recovery in C++.
- [x] Implement AST-aware highlighting with every suggested color/style category.
- [x] Implement ANSI and standalone HTML/CSS output in C++.
- [x] Pass valid/invalid-input, AST-shape, fidelity, CLI, browser, sanitizer, and CI checks.
- [x] Supply build/run instructions and examination notes.
- [x] Record more than 10 genuine, descriptive development commits.
- [ ] Arrange examiner access and personally rehearse explanation/live modification.

The handoff is identified by the `phase1-final` tag. The implementation and test evidence are mapped in [verification.md](verification.md). The commit count is evidence of the recorded changes, not a fabricated history of earlier work.
