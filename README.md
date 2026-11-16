# B-Minor compiler project

Phase 1: lexical analysis, parsing, an abstract syntax tree, error recovery, and syntax highlighting.

## Current status

Implementation is in progress. Phase 1 will use C++17 with a handwritten lexer, recursive-descent parser, and ANSI/HTML rendering. Semantic analysis and code generation are outside this phase.

The user selected the textbook B-Minor definition in Douglas Thain's [Appendix B](https://dthain.github.io/books/compiler/chapterB.pdf), rather than a year-specific extended dialect, and stated that the professor had waived the handout's restriction on AI assistance. Implementation decisions for underspecified corners will be documented explicitly.

The private remote is [Parastoo-Kahlaee/bminor-compiler](https://github.com/Parastoo-Kahlaee/bminor-compiler). Development commits will record actual work as it is completed.

## Reading order

1. [Requirements and grading](docs/requirements.md)
2. [Lexical specification checklist](docs/lexical-design.md)
3. [Parser and AST design](docs/parser-design.md)
4. [Highlighting and output rules](docs/highlighting.md)
5. [Verification and examination plan](docs/verification.md)
6. [Development history plan](docs/development.md)
7. [How to use the EBNF appendix](docs/appendix-notes.md)

## Source documents

- `فاز اول پروژه کامپایلر.pdf`: 18 pages. References to the handout in these notes use its printed page numbers.
- `ضمیمه 1.pdf`: 19 pages, titled *EBNF: A Notation to Describe Syntax*. It explains grammar notation; its Python, integer, and set examples do not specify B-Minor.

All documentation and proposed commit messages are in English. Use this same repository through all three phases once it is connected to GitHub. Only phase 1 is planned here.
