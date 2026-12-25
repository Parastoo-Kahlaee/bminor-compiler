# Person 1 requirement coverage

The section numbers below refer to the supplied Phase 2 assignment. Printed
pages 9 and 10 (PDF pages 10 and 11) contain evaluation and group-work rules.

| Requirement | Implementation / evidence | Status |
| --- | --- | --- |
| Continue Phase 1 and preserve its features | Separate `resolve` API; unchanged parser/lexer behavior; original 35 test groups | Implemented |
| Section 1: complete symbol fields | `Symbol`, `Declaration`, `Reference`, `DeclaredType`, `FunctionSignature` | Implemented |
| Hierarchical global/function/block scopes | `Scope`, parent/children IDs, scope spans | Implemented |
| Register variables, functions, parameters | `Resolver::declare`, isolated prototype scopes | Implemented |
| Two passes for declarations and resolution | `Resolver::run` | Implemented |
| Forward-reference restrictions | Position-aware lookup; prototype and recursion tests | Implemented |
| Prototype/definition identity and duplicate bodies | Declaration history; one implementation location; duplicate error | Implemented |
| Prototype/definition type compatibility | All declaration signatures exposed to Person 2 | Person 2 integration |
| Section 2: nearest lexical declaration | `SymbolTable::lookup`, identifier bindings | Implemented |
| Undefined names with exact positions | `undefined-symbol` diagnostics | Implemented |
| Same-scope duplicates versus outer shadowing | Error versus warning; previous declaration spans | Implemented |
| Distinct identities for same-named symbols | Stable IDs, binding and shadowing tests | Implemented |
| Definition and reference locations | Identifier spans for declarations and all uses | Implemented |
| Section 4 support: visible symbols at cursor | `scope_at`, `visible_symbols`, declaration-order filtering | Implemented API |
| Section 4 support: symbol at position | `symbol_at`, exact resolved identity | Implemented API |
| Completion context, prefix/ranking, expected type and hover display | Consume query API | Person 3 integration |
| Section 5: undefined/duplicate/shadow/unused diagnostics | Severity, code, message, span, related span | Implemented |
| Read/write distinction and unused variables | Access records and `is_used` | Implemented |
| Initialization metadata | Declaration-time flags and access history | Implemented |
| Use-before-initialization warnings | Requires path-sensitive analysis | Person 2 integration |
| Machine-readable common diagnostics | Resolver records expose all required source fields | Person 3 serialization |
| Continue after errors | Independent-error, recovery, mutation and malformed-input tests | Implemented |
| Avoid hard-coded examples and string-only completion | General AST traversal and lexical binding; queries use symbol IDs | Implemented |
| Design documentation and limitations | `design.md`, `interfaces.md` | Documented |
| Explanatory AST and scope diagrams | `diagrams.md` and checked runtime listings | Documentation aid; not a separately mandated export feature |
| Positive/negative tests and demonstrations | `symbol_tests.cpp`, three source fixtures, inspection driver | Implemented |
| Initial interface coordination | Proposed contracts and integration gates in `interfaces.md` | Ready for team review |

The symbol/scope and name-resolution categories together account for 40/100
project points. Their type-dependent boundary (signature compatibility) must be
tested again once Person 2's implementation is integrated. Completion, type
checking, and common serialization are not claimed as completed by this change.

## Individual-participation rules

The assignment does not prescribe branch names, pull requests, a merge method,
or a mandatory merge into `main`. It requires a shared repository, continued
development of a member's Phase 1 code, preserved history, and individually
verifiable contributions. As a team workflow, merge tested components into the
shared integration branch (normally `main`) so the final submitted revision
contains all components. A normal merge commit keeps the feature commits and
their authorship intact. This is a workflow recommendation, not an additional
assignment rule.

- Preserve the selected member's original Phase 1 history and authorship.
- Each member uses their own account for their actual implementation, tests,
  documentation, and review contributions throughout development.
- Commit messages explain substantive changes; empty commits, cosmetic-only
  commits, artificial splitting, and rewritten timestamps are not evidence of
  participation.
- Retain authorship when merging other members' work. Do not attribute the whole
  team's changes to the integration coordinator.
- A contribution summary supplements real history and review evidence; it does
  not replace them. The final grade depends on verified individual participation,
  not membership, commit count, or correctness of the final output alone.
