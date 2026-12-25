# Symbol table and name-resolution design

## Goals and references

This component implements sections 1 and 2 of the Phase 2 assignment, the
symbol-table queries needed by section 4, and the name-related diagnostics in
section 5. The assignment's final two pages define the evaluation criteria and
individual-contribution requirements. The language reference is
[B-Minor, Appendix B](https://dthain.github.io/books/compiler/chapterB.pdf),
particularly B.5 (C-style scope) and B.6 (functions and prototypes). The assignment
takes precedence where it specifies stricter requirements, such as a warning
for shadowing and informational output for unused variables.

## Data model

See [AST and scope diagrams](diagrams.md) for a concrete example and complete
parser/resolver output for the scope demonstration source.

`SymbolTable` owns vectors of scopes and symbols. IDs index those vectors. A
scope stores its parent, children, source span, declaration-order symbol list,
and a hash map from name to symbol ID. A symbol stores all fields listed in the
assignment: name, kind, declared type, enclosing scope, declaration location,
reference locations, optional function signature, initialization flag, and read
usage flag. It additionally records declaration history and the location of a
function implementation.

Declared types retain their actual AST syntax and a display string. For example,
`array [2] array [3] integer` retains both dimension expression nodes. Function
signatures retain the return type and ordered parameter types without making
parameter names part of type identity. Type comparison is a separate pass.

AST bindings are stored externally, keyed by `const Node*`. This preserves the
existing parser, AST dump, and Phase 1 tests. It also avoids introducing pointers
from the AST into a movable symbol vector. The AST must outlive the result.

## Two-pass algorithm

1. Register all global declarations, prototypes, and definitions. Preserve the
   source position at which each declaration becomes visible.
2. Visit declarations and function bodies, create function/prototype/block
   scopes, and resolve each identifier from the innermost scope outward.
3. Emit unused-variable information from the collected read flags and order
   diagnostics by source location and severity.

Collecting globals is not permission to use them before their declaration.
A direct recursive call is valid because the function declarator precedes its
body. A call to a later function requires an earlier visible prototype. Mutual
recursion therefore needs suitable prototypes. The same source-order rule applies
to globals used by earlier function bodies.

## Scope decisions

- Function parameters and declarations directly in the body share a scope. A
  local declaration with the same name as a parameter is a duplicate error.
- Each nested brace-delimited block creates a child scope. Leaving it restores
  outer visibility; sibling blocks cannot see one another's locals.
- A declaration becomes visible after its type/declarator, before its initializer.
  An array bound can therefore refer to an outer name before the new array name
  becomes visible. A self-reference in an initializer resolves to the new local;
  whether it reads an uninitialized value is Person 2's responsibility.
- An earlier use can still select an outer symbol if a same-named local has not
  yet become visible. Queries after resolution preserve this source-order rule.
- Prototype parameter names are stored in isolated prototype scopes. Nested
  function-type parameters also have isolated scopes. They never become locals
  in an unrelated function body.
- Parameters are processed left to right, allowing a later parameter's array
  bound to resolve an earlier parameter name. Type legality is checked later.
- A local function prototype is visible only in its declaring lexical scope.
  This component models lexical declarations, not linker-level external identity.
- The parser allows declarations as unbraced control bodies. Such declarations
  belong to the enclosing scope; only explicit blocks create block scopes.
  Changing that grammar or adopting a different rule requires a coordinated
  language decision and tests.

Repeated function declarations in one scope share an identity and retain every
signature for later comparison. A second body is an error. A variable/function
collision, repeated variable declaration, or repeated parameter name is an
error. The original symbol is never overwritten by a rejected declaration.
Nested declarations that hide a visible outer symbol produce warnings. Prototype
parameter names are descriptive and do not produce shadowing warnings.

## References, reads, and initialization

Each resolved occurrence records its exact identifier span and access kind.
Plain assignment writes its target; increment/decrement reads and writes it.
Grouping preserves the access kind. Array indexing propagates the target access
to the base and always reads the index. Function callees and call arguments are
read. An array written but never read is still eligible for unused-variable info.

`is_used` records any read, including a read in a nested scope that resolves to
the symbol. Parameters and functions retain this flag, but this pass emits the
required unused-variable info only for variable symbols.

`is_initialized` describes the declaration: parameters/functions are available,
globals and arrays have language default initialization, and scalar locals need
an explicit initializer. It is not updated merely because an assignment appears
somewhere later. Flow-sensitive use-before-initialization analysis needs a state
at each program point and belongs to Person 2.

## Error recovery and queries

Undefined uses get no binding and produce one name diagnostic each. Traversal
continues into other expressions and statements, including initializers and
bodies of rejected duplicate declarations. `ErrorStmt` placeholders and empty
loop clauses are skipped safely. The resolver analyzes whatever valid AST the
parser retained; it cannot reconstruct a discarded function or block.

The query layer finds the innermost retained scope, filters by declaration
position, and removes hidden outer names. Results are alphabetically sorted for
determinism, not ranked as completion suggestions. Hover consumers use the exact
bound identifier rather than a global spelling search.

Scopes and tokens have half-open source ranges. A cursor at EOF belongs to the
global scope. Leading whitespace is included in the global range. Line and
column are one-based, with the lexer's byte and CRLF conventions.

## Complexity and limits

Let N be AST size, D lexical depth, and S the number of symbols. Traversal visits
the retained nodes and performs expected constant-time name lookups per scope,
so a typical reference costs O(D). Function redeclaration history adds a linear
scan of that symbol's declarations for visibility. Diagnostic sorting costs
O(E log E) for E diagnostics. Visible-symbol queries inspect the enclosing scopes
and sort their distinct visible names. `symbol_at` currently scans identifier
bindings; a source-position index can replace that scan if profiling justifies it.

Memory is proportional to nodes indexed, scopes, symbols, declarations, and
references, plus formatted type strings. Existing parser depth/height limits
still apply. IDs and borrowed syntax views belong to one parse; reparse and
resolve again after editing. This is a single-source-file front-end component;
cross-file linking, type checking, path-sensitive initialization, and repairing
the parser's incomplete-block recovery are outside this component.
