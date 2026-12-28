# Phase 2 documentation

The project continues the existing C++17 Phase 1 implementation and preserves
its history.

## Person 1: symbols and name resolution

- Symbol table with hierarchical global, function, block, and prototype scopes.
- Two-pass declaration collection and lexical name resolution.
- Source-order visibility, forward references, prototypes, and recursion.
- Read, write, and read-write reference tracking.
- Scope and symbol queries by source position.
- Diagnostics for undefined symbols, duplicate declarations, shadowing, and
  unused variables.
- Positive and negative tests (`tests/symbol_tests.cpp`), example programs, and
  an inspection driver (`examples/resolution_driver.cpp`).

Main code: `src/symbol.cpp` and `src/resolver.cpp`.

## Person 2: type checking and initialization analysis

- Structural scalar, array, and function types.
- Type annotations on expression AST nodes.
- Type rules for operators, assignments, arrays, initializers, calls, returns,
  and boolean control conditions.
- Signature compatibility between prototypes and definitions.
- Error recovery that avoids cascading diagnostics.
- Use-before-initialization warnings across branches and loops.
- Positive and negative tests (`tests/type_tests.cpp`), example programs, and a
  demonstration driver (`examples/semantic_driver.cpp`).

Main code: `src/type.cpp`, `src/type_checker.cpp`, and `src/initialization.cpp`.

## Documents

- [Design report](design.md): symbol table and name-resolution design.
- [Type checking and initialization](type-checking.md): type rules, recovery,
  analysis model, demo commands, and limitations.
- [Interfaces and integration](interfaces.md): contracts for Persons 2 and 3.
- [Requirement coverage](requirements.md): Person 1 assignment-to-implementation mapping.
- [Testing and demonstration](testing.md): name-resolution commands and examples.
- [AST and scope diagrams](diagrams.md): syntax structure, scope hierarchy, and resolved bindings.
- [Contribution record](contributions.md): Person 1 work packages and participation evidence.

## Commands and remaining work

The main `bminor` CLI remains the Phase 1 interface. `make resolution-example`
builds the name-resolution driver, and `make semantic-example` builds the type
checking driver. Completion context/ranking, hover presentation, and unified
machine-readable output belong to the remaining Phase 2 assignment.

## Grading categories

Person 1's work covers symbol table/scope management (25/100) and name
resolution/scope analysis (15/100). Person 2's work covers type checking
(25/100). Both contribute to diagnostics (10/100) and
quality/testing/documentation (10/100). These are project category weights, not
a prediction of an individual's grade.
