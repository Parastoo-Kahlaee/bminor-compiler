# Parser and AST design

The parser is handwritten recursive descent in `src/parser.cpp`. The complete accepted syntax is in [grammar.ebnf](grammar.ebnf); [language.md](language.md) identifies the selected baseline and explicit choices. Tokens are copied without whitespace/comments for parsing, while the original token stream remains available for rendering.

## Predictive decisions and grammar compatibility

No production has direct or indirect left recursion. Binary levels use loops, and assignment, power, and unary operators recurse only after consuming their operator. Calls and indexes use suffix loops after a primary has been consumed. Type recursion consumes `array` or `function` before descending.

Let `E` be the expression-start set: identifier, integer/boolean/string/character literal, `(`, `-`, or `!`. These are the relevant FIRST/FOLLOW and lookahead decisions:

| Decision | FIRST / selection | FOLLOW or stopping tokens |
| --- | --- | --- |
| Program declaration | identifier | EOF |
| Scalar / array / function type | Four scalar keywords / `array` / `function`, disjoint | `=`, `;`, `,`, `)`, or the parameter `(` after a function return type |
| Optional parameter list | identifier | `)` selects the empty list |
| Optional array parameter dimension | `E` | `]` selects the empty dimension |
| Variable initializer | `=` selects an initializer | `;` selects no initializer |
| Initializer | `{` selects a list; `E` selects an expression | `,`, `}`, `;` |
| Declaration versus identifier expression in a statement | identifier plus `:` versus identifier plus another token | Uses two significant tokens, not one |
| Other statement alternatives | `{`, `if`, `for`, `return`, `print`, `;`, or `E` | Block `}`, EOF, next statement, or `else` |
| Optional return/print expression | `E` | `;` selects empty |
| Optional for expressions | `E` | `;` or `)` selects empty for that slot |
| Primary | identifier, each literal kind, or `(`, disjoint | Access/postfix/binary suffixes or an expression terminator |
| Optional call arguments | `E` | `)` selects empty |
| Expression completion | Consume operators owned by the current level | `;`, `,`, `)`, `]`, `}`, EOF, or an operator handled by an enclosing level |

The optional `else` has the usual FIRST/FOLLOW conflict: `else` can follow a nested statement and begin the optional branch. `statement()` explicitly consumes it for the nearest unmatched `if`. This disambiguation plus the two-token declaration decision means the implementation is predictive recursive descent with limited lookahead; it is not described as a conflict-free LL(1) grammar.

Function declarations are factored after their parsed type. A direct `function` type permits a prototype semicolon or, at global level, `=` followed by a block. A value type permits an optional value/list initializer followed by a semicolon. Local function definitions are rejected. `void` is accepted only while reading a function return type, and unsized arrays only while reading parameter types.

## Expression precedence

Highest to lowest:

| Level | Operators/forms | Associativity |
| --- | --- | --- |
| Primary/access | Literals, names, grouping, calls, indexes | Repeated access suffixes left to right |
| Postfix | `++`, `--` | Left |
| Unary | `-`, `!` | Right |
| Power | `^` | Right |
| Multiplicative | `*`, `/`, `%` | Left |
| Additive | `+`, `-` | Left |
| Comparison | `<`, `<=`, `>`, `>=`, `==`, `!=` | Left |
| Logical and | `&&` | Left |
| Logical or | `\|\|` | Left |
| Assignment | `=` | Right |

This follows the baseline's grouped comparison level and unary-before-power order. Right-associative power is an explicit choice. The tests verify AST structure for these decisions, rather than only checking whether parsing succeeds. Assignment targets and operand types are semantic questions deferred to later phases.

## AST representation

`Node` in `include/bminor/ast.hpp` holds a kind, half-open source span, optional textual value, nullable type annotation, and uniquely owned children. All semantic annotations remain null in phase 1. Locations use the first token of the entire construct; `GroupExpr` preserves the opening-parenthesis position rather than silently using the inner expression's position.

Child order is consistent:

| Node | Children |
| --- | --- |
| Program / block | Declarations or statements in source order |
| Variable/function declaration | Identifier leaf, declared type, optional initializer or function body |
| Scalar type | None; type spelling is stored as text |
| Array type | Optional dimension expression, then element type |
| Function type | Return type, then parameters |
| Parameter | Identifier leaf, declared type |
| If | Condition, then statement, optional else statement |
| For | Initializer, condition, step, body; absent expressions use `EmptyStmt` placeholders at their delimiters |
| Return / print / expression statement | Zero or more relevant expressions |
| Assignment / binary | Left operand, right operand; operator in text |
| Unary / postfix / grouping | Operand |
| Call | Callee, then arguments |
| Index | Base, index expression |
| Initializer list | Elements, including nested lists |
| Literal / identifier | None; exact spelling in text |

`dump_ast` prints kind, text, filename/line/column, and `type=null`, making the required metadata inspectable during examination.

## Panic-mode recovery

A syntax error records the offending token's span and throws an internal `ParseError` to a declaration or block-statement boundary. `synchronize` then skips to a semicolon, an enclosing closing brace, a declaration start, or (inside a block) `if`, `for`, `return`, `print`, or an opening block.

Recovery tracks braces already consumed since the failed attempt. This prevents an initializer-list closing brace from being mistaken for the end of the surrounding function. At a block's own closing brace, recovery returns without consuming it; the block parser owns that delimiter. At global level, a stray closing brace is consumed. A boundary is reused only after the failed attempt has made progress, so the parser cannot repeatedly fail at the same unchanged token.

Completed later nodes are retained in a partial program tree. An incomplete construct can be discarded; recovery is best-effort, not a repair algorithm. EOF terminates recovery. Invalid lexical regions remain in the original token stream and can still be rendered.

A cached node height also bounds total AST depth to 256, so combining several individually short operator chains cannot create an unsafe tree. Recursive nesting is guarded at 256 active parser recursion entries, and a binary/access/postfix suffix loop permits up to 256 links at its level. Oversized constructs receive diagnostics and recovery rather than exhausting the call stack. Those are documented resource limits, not additional language features.

The tests cover several independent errors, missing semicolons and types before `return`, missing types before a closing brace or the next declaration, broken initializer lists, stray braces, deep expressions, long chains, and a deterministic malformed-input sweep.
