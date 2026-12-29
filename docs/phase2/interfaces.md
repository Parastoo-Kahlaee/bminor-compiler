# Semantic interfaces and integration order

## Ownership

| Area | Owner | Interface |
| --- | --- | --- |
| Symbols, scopes, declaration collection, name binding, read/write references | Person 1 | `symbol.hpp`, `resolver.hpp` |
| Type algebra, signature compatibility, expression annotations, definite assignment | Person 2 | Consumes declaration syntax and resolved symbol IDs |
| Completion context/ranking, hover presentation, common diagnostic output, CLI | Person 3 | Consumes position queries and resolution diagnostics |

This document defines the Person 1 interface for integration. It does not record
approval or completed review by the other members.

## Pipeline and lifetime

1. Keep the existing lexer and parser stages independently callable.
2. Keep `ParseResult::root` alive and structurally unchanged while using a
   `ResolutionResult`. Call `resolve(*parsed.root)` even when parsing recovered
   some valid declarations alongside errors.
3. Run type checking against the same tree and resolution result. Adding type
   annotations is safe; deleting or replacing nodes invalidates borrowed pointers.
4. Run flow analysis with state indexed by `SymbolId` at each program point.
5. Combine diagnostics from all stages and answer editor queries.

Do not invoke semantic checking from the parser. Phase 1 tests deliberately
accept syntax that may later be rejected by name resolution or type checking.

## Identity and lookup

`SymbolId` and `ScopeId` are indices stable for the lifetime of one result. They
are not persistent across reparses. Store IDs rather than pointers into vectors
while adding entries. Symbols in different scopes have different IDs, even when
their names match. Repeated function prototypes and at most one definition in the
same scope share one ID. Prototype parameter names have their own scope.

- `result.binding(identifier)` returns the binding for a declaration name or
  valid identifier use; an undefined use or rejected duplicate has no binding.
- `result.table.lookup(scope, name, position)` searches the lexical chain and
  enforces the declaration's visibility position.
- `result.table.scope_at(position)` returns the innermost retained scope.
- `result.table.visible_symbols(position)` returns only visible names, removing
  shadowed outer entries, in deterministic alphabetical order.
- `result.symbol_at(position)` uses the binding of the exact identifier token;
  it does not guess by spelling. Punctuation, trivia, and unresolved uses return
  no symbol.
- `result.table.declaration_at(id, position)` selects the latest declaration
  visible at that point. Use it for the signature applicable at a call site.

All position queries require the exact filename and one-based line and column.
They compare line/column, not the query's `offset`. Use the lexer's byte-column
convention: tabs count as one column and CRLF as one newline. Spans are half-open;
EOF is accepted in the global scope. Queries assume valid source coordinates.
`node_scopes` records visited semantic nodes and scope-owning nodes; it is not a
complete index of every syntactic child. Use `scope_at` for cursor queries.

## Type-checker handoff

`DeclaredType` keeps a borrowed `Type` AST node and a readable spelling. The
spelling is for display, **not type equality**. It preserves array dimensions in
the syntax tree and supports nested arrays and function-valued parameters.

Each symbol retains every accepted `Declaration`, including its own signature,
name span, syntax node, visibility location, and definition flag. Person 2 must
compare these signatures, reject mismatches, and enforce all B-Minor type rules.
The resolver intentionally does not reject a name-compatible prototype pair
solely because its types differ. Duplicate function bodies are already rejected.

`Symbol::signature` and `type` reflect the first accepted declaration;
`implementation_loc` identifies the body when present. `definition_loc` is the
first declaration location, as required by the project's symbol-table field.

`references` records reads, writes, and read-writes. A plain assignment target is
a write; postfix increment/decrement is a read-write. Array indices are reads
even when the selected element is written. `is_used` means at least one read or
read-write exists in the retained tree. The resolver reports unused variables
as informational diagnostics; it does not report unused prototype parameters.

`is_initialized` records **declaration-time state**, not a flow-analysis result:
parameters and functions are available, globals and arrays have language default
initialization, and scalar locals need an explicit initializer. Initializer
validity and self-initialization still require the later passes. Do not set one
global boolean after visiting an assignment and treat it as definite assignment
through branches or loops. Person 2 owns use-before-initialization warnings.

## Diagnostic handoff

Resolution diagnostics contain a span, severity, stable code, message, and an
optional related span pointing to the previous/hidden declaration.

| Code | Severity |
| --- | --- |
| `undefined-symbol` | Error |
| `duplicate-declaration` | Error |
| `shadowing` | Warning |
| `unused-variable` | Info |

Person 3's common serializer can map these fields directly to `severity`,
`message`, `file`, `line`, `column`, and `length`. For these identifier diagnostics,
`length = span.end.offset - span.begin.offset`. Preserve lexer/parser diagnostics
too. `result.has_errors()` ignores warning and info messages. A resolver result
without errors is not a guarantee of syntactic or type correctness.

## Parallel development and integration checks

Person 3 now consumes the concrete Person 2 `TypeCheckResult::type_at`,
`declaration_types`, and structural `accepts` interfaces. See [editor.md](editor.md)
for the editor API, JSON schema, recovery contract, commands and limitations.
`Node::open_ended` and `Scope::open_ended` mark EOF-recovered blocks; only these
scopes include their end position. Existing closed-scope queries remain half-open.

Person 2 can build type primitives and tests against the retained declaration
syntax. Person 3 can build output adapters and context logic against the query
API. Neither needs to reimplement name resolution. Keep each member's feature
tests alongside their implementation and add them to `make test`.

Before merging the full pipeline, verify:

1. A type mismatch after a valid binding is reported once by type checking.
2. An undefined identifier does not produce a cascade of unrelated type errors.
3. Completion and hover select the same symbol ID as name resolution.
4. Warning/info-only input does not return a source-error status.
5. Existing lexer/parser/highlighter tests still pass independently.
6. Incomplete-input support retains the correct enclosing scopes. The existing
   parser can discard a function with a missing closing brace; Person 3's recovery
   changes must preserve that structure before querying it.
