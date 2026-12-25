# AST and scope diagrams

## What the assignment requires

Section 1(a), printed page 2 (PDF page 3), requires scopes to be organized as a
tree reflecting program blocks, with lookup proceeding outward from the current
scope. Its figure illustrates that organization. It does not explicitly require
a graphical export command or a separately submitted chart.

Sections 1 and 3 require traversal of the AST and, in the type-checking component,
computed type annotations. They do not explicitly request a graphical AST
export either. These diagrams document the structures already implemented.

All examples below refer to
[`examples/phase2_scopes.bminor`](../../examples/phase2_scopes.bminor).
The node names, scope IDs, symbol IDs, and source locations were checked against
the parser and resolver output. GitHub renders the Mermaid diagrams directly.

## AST: the nested block

The block on lines 7-10 contains a declaration followed by a print statement:

```bminor
{
    value: boolean = true;
    print value;
}
```

This is the actual subtree rooted at `BlockStmt @7:5`; nodes outside this block
are omitted from the drawing. Solid arrows are AST child relationships, with
children shown in source order.

```mermaid
flowchart TD
    B["BlockStmt @7:5"] --> D["VarDecl @8:9"]
    B --> P["PrintStmt @9:9"]
    D --> N["Identifier value @8:9"]
    D --> T["Type boolean @8:16"]
    D --> L["BooleanLiteral true @8:26"]
    P --> U["Identifier value @9:15"]
```

The declaration name at `8:9` and the use at `9:15` are distinct AST nodes.
Resolution binds both to symbol **5**, the boolean local in scope **3**. The
`Type boolean` node records the declared syntax; computed expression annotations
are still `null` until Person 2's type checker runs.

The existing command prints the complete AST, including source positions:

```sh
make
./build/bminor --ast examples/phase2_scopes.bminor
```

A checked-in [complete AST listing](figures/phase2-scopes.ast.txt) is available
for reading without building. Regenerate it with:

```sh
./build/bminor --ast examples/phase2_scopes.bminor > docs/phase2/figures/phase2-scopes.ast.txt
```

## Scope hierarchy: سلسله‌مراتب حوزه‌ها

This shows all five scopes produced for the same source file. Each box lists
the symbols declared directly in that scope. Arrows point from parent to child;
name lookup follows the reverse direction.

```mermaid
flowchart TD
    G["Scope 0: global<br/>#0 value: integer<br/>#1 next: function integer (integer)<br/>#2 main: function integer ()"]
    P["Scope 1: next prototype, line 2<br/>#3 n: integer parameter"]
    M["Scope 2: main body, lines 4-15<br/>#4 value: integer<br/>#6 write_only: integer"]
    B["Scope 3: nested block, lines 7-10<br/>#5 value: boolean"]
    F["Scope 4: next definition, lines 17-20<br/>#7 n: integer parameter"]
    G --> P
    G --> M
    M --> B
    G --> F
```

The `next` prototype and definition share symbol **1**, but their parameter
declarations occupy different scopes. Parameters and the outer function body
share a single scope. There is no separate block scope for the unbraced `if`
body on line 18. Blocks in the AST and scopes are related structures, not a
one-to-one copy of one another.

## Following a name through the scopes

| Identifier use | Starting scope | Resolved declaration | Reason |
| --- | --- | --- | --- |
| `value` at `5:11` | 2 | Symbol 0, global integer at `1:1` | Local `value` is not declared yet |
| `value` at `9:15` | 3 | Symbol 5, boolean at `8:9` | Nearest visible declaration |
| `value` at `11:16` | 2 | Symbol 4, integer at `6:5` | Nested scope has ended |
| `next` at `11:11` | 2 | Symbol 1, prototype at `2:1` | Search reaches the global scope |
| `n` at `19:17` | 4 | Symbol 7, parameter at `17:25` | Definition's parameter, not prototype's parameter |

```sh
make resolution-example
./build/resolve-example examples/phase2_scopes.bminor 9 15
```

The result includes `visible: main next value` and selects the boolean symbol at
the cursor. The complete scope/symbol listing is available in
[the resolver output](figures/phase2-scopes.symbols.txt). Regenerate it with:

```sh
./build/resolve-example examples/phase2_scopes.bminor > docs/phase2/figures/phase2-scopes.symbols.txt
```

Warnings and informational diagnostics go to standard error and are not part
of that listing. These are documentation snapshots; the implementation traverses
the actual input AST and does not rely on the diagrams or saved listings.
