# Phase 2 documentation

The project continues the existing C++17 Phase 1 implementation and preserves
its history.

## Person 1: symbols and name resolution

Person 1 covers the symbol table, lexical scopes, name resolution, reference
tracking, scope/symbol queries, related diagnostics, and their tests.

## Person 2: type checking and initialization analysis

Person 2 covers the following work:

- Structural scalar, array, and function types.
- Type annotations on expression AST nodes.
- Type rules for literals, operators, assignments, lvalues, arrays, initializers,
  function calls, returns, `print`, and boolean control conditions.
- Signature compatibility between prototypes and definitions, using the
  declaration visible at each call site.
- Error recovery that avoids cascading diagnostics.
- Use-before-initialization warnings across branches and loops.
- Positive and negative tests (`tests/type_tests.cpp`), example programs, and a
  demonstration driver (`examples/semantic_driver.cpp`).

The main code is in `src/type.cpp`, `src/type_checker.cpp`, and
`src/initialization.cpp`.

## Documents

- [Design report](design.md): algorithms, scope rules, data structures, and limits.
- [Interfaces and integration](interfaces.md): contracts for Persons 2 and 3.
- [Requirement coverage](requirements.md): assignment-to-implementation mapping.
- [Testing and demonstration](testing.md): commands, examples, expected results.
- [AST and scope diagrams](diagrams.md): syntax structure, scope hierarchy, and resolved bindings.
- [Type checking and initialization](type-checking.md): Person 2 rules, recovery,
  analysis model, demo commands, and limitations.
- [Contribution record](contributions.md): work packages and participation evidence.

## Commands and remaining work

The main `bminor` CLI remains the Phase 1 interface. `make resolution-example`
builds a separate inspection program for name resolution, and
`make semantic-example` does the same for type checking and initialization
warnings. Completion context/ranking, hover presentation, and
unified machine-readable output belong to the remaining Phase 2 assignment.

## Grading categories

Person 1's work covers symbol table/scope management (25/100) and name
resolution/scope analysis (15/100). Person 2's work covers type checking
(25/100). Both contribute to diagnostics (10/100) and
quality/testing/documentation (10/100). These are project category weights, not
a prediction of an individual's grade.
