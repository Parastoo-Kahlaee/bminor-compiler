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

## Ambiguities and missing inputs

1. **Language definition:** The handout refers to the language taught in class (page 4). The token table on page 8 lists categories and examples rather than a complete keyword, operator, and grammar specification. The grammar pictured on page 11 is explicitly a C example. The EBNF appendix does not fill this gap. Do not silently substitute a public B-Minor variant or the C grammar.
2. **Output formats:** Page 7 asks for at least one of the stated formats, while the rubric on pages 15–16 refers to ANSI and HTML/CSS. Supporting both is the recommended implementation target, while retaining this distinction in the requirements record.
3. **Integer signs:** The page 8 table says decimal signed integers, but does not define how signs interact with arithmetic operators or longest match. Confirm whether the lexer treats signs separately and the parser handles unary operators.
4. **Literal rules:** The complete escape set, literal limits, accepted encodings, and integer range must come from the course definition. Single ASCII characters or escapes are mentioned for character literals on page 8.
5. **Color values:** Page 14 names colors and styles but supplies no RGB or hexadecimal codes. Concrete values must be recorded as implementation choices.
6. **AI and individual work:** Pages 17–18 require personal work and prohibit direct AI code generation. An AI-written implementation cannot be described as satisfying those conditions without a course-approved exception.
7. **Deadline and schedule:** No submission deadline or exact required time interval between commits is given in these PDFs. The minimum count alone does not satisfy the requirement to distribute meaningful commits during development.

## Completion checklist

- [x] Read both supplied documents and inspect the image-based token and color tables.
- [x] Separate phase 1 requirements from the overall project introduction.
- [ ] Resolve the allowed role of AI assistance.
- [ ] Obtain the complete course B-Minor specification.
- [ ] Create and verify the private GitHub repository and examiner access.
- [ ] Implement the lexer and all lexical rules in C++.
- [ ] Complete and verify the B-Minor grammar and parser strategy.
- [ ] Implement the parser, AST, and panic-mode recovery in C++.
- [ ] Implement AST-aware highlighting and both recommended output formats in C++.
- [ ] Pass valid-input, invalid-input, source-fidelity, and output checks.
- [ ] Write build/run instructions and an implementation report.
- [ ] Accumulate at least 10 genuine, descriptive development commits over the actual work period.
- [ ] Review the final revision and optionally tag it `phase1-final`.
- [ ] Rehearse explanation and live modification of the actual code.
