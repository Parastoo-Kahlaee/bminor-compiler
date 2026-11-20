# Language baseline and phase boundary

This project follows [Appendix B of Douglas Thain's *Introduction to Compilers and Language Design*](https://dthain.github.io/books/compiler/chapterB.pdf), second edition, revision July 28, 2026.

The lexical rules, grammar, and parser notes in this repository are the formal specification for this implementation. The C grammar on page 11 of the handout illustrates EBNF notation.

Included syntax covers the four atomic types, arrays, function types/prototypes/definitions, declarations, expressions, calls and indexing, postfix increment/decrement, blocks, if/else, for, return, and print. `void` is permitted only as a function return type. Unsized arrays are permitted in parameter types. Nested function definitions are rejected; local prototypes may be declared.

Explicit choices for details that the informal reference does not fully settle:

- Decimal signs are operators; unary minus belongs to the parser.
- Comparisons share one left-associative precedence level, as grouped in the reference table. Exponentiation and assignment are right-associative. Unary minus/not bind more tightly than exponentiation, following that table.
- Empty statements, empty print lists, and omitted for-loop expressions are accepted. A for initializer is an expression, not a declaration.
- Array dimensions use expression syntax. Initializer lists may be nested but have no trailing comma.
- Identifiers and decoded strings may contain up to 256 characters. Escapes follow the textbook's permissive backslash rule.
- `while` is reserved but not implemented as a statement. No `auto`, floating point, hexadecimal/binary numbers, ternary expressions, compound assignment, prefix increment, or extra control-flow extensions are added.

Phase 1 recognizes syntax. It does not check identifier binding, main-function requirements, expression types, assignment targets, integer ranges, constant global initializers, array sizes, call signatures, or return types. Those require later semantic work. Every AST node reserves a nullable type annotation, and that field remains unset. No symbol table, type checker, CFG, call graph, refactoring engine, evaluator, or code generator is implemented.
