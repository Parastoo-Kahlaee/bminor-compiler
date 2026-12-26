# Phase 2: Person 1 documentation

Person 1 covers the symbol table, lexical scopes, name resolution, reference
tracking, scope/symbol queries, related diagnostics, and their tests. The project
continues the existing C++17 Phase 1 implementation and preserves its history.

- [Design report](design.md): algorithms, scope rules, data structures, and limits.
- [Interfaces and integration](interfaces.md): contracts for Persons 2 and 3.
- [Requirement coverage](requirements.md): assignment-to-implementation mapping.
- [Testing and demonstration](testing.md): commands, examples, expected results.
- [AST and scope diagrams](diagrams.md): syntax structure, scope hierarchy, and resolved bindings.
- [Type checking and initialization](type-checking.md): Person 2 rules, recovery,
  analysis model, demo commands, and limitations.
- [Contribution record](contributions.md): work packages and participation evidence.

The main `bminor` CLI remains the Phase 1 interface. `make resolution-example`
builds a separate inspection program for this component, and
`make semantic-example` does the same for type checking and initialization
warnings. Completion context/ranking, hover presentation, and
unified machine-readable output belong to the remaining Phase 2 assignment.

The grading categories relevant here are symbol table/scope management (25/100)
and name resolution/scope analysis (15/100), with shared contributions to
diagnostics (10/100) and quality/testing/documentation (10/100). These are
project category weights, not a prediction of an individual's grade.
