# Type checking and initialization analysis

## Files and interface

| File | Content |
| --- | --- |
| `include/bminor/type.hpp`, `src/type.cpp` | Structural type algebra |
| `include/bminor/semantic_diagnostic.hpp`, `src/semantic_diagnostic.cpp` | Diagnostic record and codes |
| `include/bminor/type_checker.hpp`, `src/type_checker.cpp` | Type rules, annotations, signature compatibility |
| `include/bminor/initialization.hpp`, `src/initialization.cpp` | Use-before-initialization analysis |
| `tests/type_tests.cpp` | Positive and negative tests |
| `examples/semantic_driver.cpp` | Demonstration program |

Run the stages in this order; the parser never calls them.

```cpp
auto parsed = Parser(tokens).parse();
auto resolved = resolve(*parsed.root);
auto types = check_types(*parsed.root, resolved);        // fills type_annotation
auto warnings = check_initialization(*parsed.root, resolved);
```

The AST must stay alive and structurally unchanged while the results are used.

## Types

The types are `integer`, `boolean`, `char`, `string`, `void`,
`array [n] T`, `array [] T`, `function R (P...)`, and an internal error type.
Equality is structural: array element and size, function result and ordered
parameter types. Parameter names and display spellings are ignored. Sizes are
evaluated, so `array [2*2] integer` equals `array [4] integer`.

## Rules

There are no implicit conversions.

| Construct | Rule | Result |
| --- | --- | --- |
| Literals | integer, `true`/`false`, char, string | own type |
| `+ - * / % ^` | both integer | integer |
| unary `-` | integer | integer |
| `!` | boolean | boolean |
| `&& \|\|` | both boolean | boolean |
| `< <= > >=` | both integer | boolean |
| `== !=` | same type; not void, array, or function | boolean |
| postfix `++ --` | integer lvalue | integer |
| `=` | scalar lvalue, value of the same type | target type |
| `a[i]` | `a` is an array, `i` is integer | element type |
| call | function type, exact arity, matching arguments | result type |
| `if`, `for` condition | boolean; an omitted `for` condition is allowed | |
| `print` | integer, boolean, char, or string | |
| `return` | no value in void functions; otherwise the exact result type | |

- An lvalue is a variable, a scalar or string parameter, or an array element,
  optionally in parentheses.
- Arguments match exactly, except that an `array [] T` parameter accepts any
  size. A function-valued argument must have exactly the declared signature.
- An initializer list must match the array shape and contain exactly as many
  elements as the declared size.
- Global initializers must be constant: literals, operators on literals, and
  lists of these. Identifiers and calls are not constant.
- Array sizes must be positive integer constants. In a parameter type, a
  non-constant bound such as `array [n]` is treated as `array []`.
- Integer literals must fit in signed 64 bits.
- A global function named `main` must return integer.
- Every prototype and definition sharing a symbol must have the same type as the
  first declaration. A call is checked against the latest declaration visible
  at the call.

Design choices where the references are silent: whole arrays and functions
cannot be assigned; arrays of functions are rejected; strings cannot be indexed;
initializer lists may not be shorter than the array.

## Recovery

The error type is compatible with everything. An undefined name already has a
resolver diagnostic, so it receives the error type silently. After a failed
operation the checker keeps a known result where the language fixes it:
comparisons and logical operators give boolean, a call gives the declared result
type, and an assignment gives the target type. All independent errors are
reported, sorted by source position.

## Initialization model

This is a forward "must" analysis over each function body. The state at a
program point is the set of local scalar `SymbolId`s assigned on **every** path
reaching it, or "unreachable".

- Parameters, globals, and arrays are initialized and are not tracked.
- A declaration removes its symbol, checks the initializer, then adds it, so
  `x: integer = x + 1;` warns.
- Plain assignment checks the value before adding the target. `++`/`--` read
  first. Operands and arguments are evaluated left to right.
- `if` intersects the states of the two branches. A branch that returns does not
  take part.
- `for`: the exit state is the state after the first test of the condition,
  because the body and step may run zero times. No fixed-point iteration is
  needed: there is no `break`, and later iterations can only add assignments.
- With an omitted or literal `true` condition, code after the loop is
  unreachable.
- The right operand of `&&` and `||` is checked, but its assignments are dropped.

Every unsafe read gets its own `use-before-initialization` warning. Warnings do
not make the exit status nonzero. `Symbol::is_initialized` is unchanged.

## Diagnostics

`SemanticDiagnostic` has the same fields as `ResolutionDiagnostic`: span,
severity, code, message, and optional related span. Codes:
`type-mismatch`, `invalid-operand`, `not-assignable`, `not-callable`,
`argument-count`, `argument-type`, `invalid-index`, `return-type`,
`non-boolean-condition`, `invalid-initializer`, `non-constant-initializer`,
`invalid-array-size`, `invalid-element-type`, `signature-mismatch`,
`integer-overflow`, `invalid-print`, `main-signature`,
`use-before-initialization`.

## Demo

```sh
make -j2 all test semantic-example
./build/semantic-example examples/phase2_types_ok.bminor          # exit 0, silent
./build/semantic-example examples/phase2_type_errors.bminor       # exit 1, 8 errors
./build/semantic-example examples/phase2_initialization.bminor    # exit 0, 4 warnings
./build/semantic-example --ast examples/phase2_types_ok.bminor    # annotated AST
make sanitize
```

## Limitations

- A missing `return` in a non-void function is not reported.
- Conditions are not evaluated (except a literal `true` loop condition), so
  `if (true) x = 1;` still leaves `x` possibly uninitialized.
- Array elements are not tracked, and constant indexes are not range-checked.
- Reads of a local inside a parameter or array-size expression are not flow
  checked.
- Statements discarded by parser recovery are invisible. A lost assignment can
  cause an extra initialization warning.
- A local prototype that shadows a global function is a separate symbol, so the
  two signatures are not compared.
- The constant evaluator uses GCC/Clang overflow built-ins.

## For Person 3

- Serialize `SemanticDiagnostic` together with resolver and parser diagnostics,
  using `semantic_code_name` for the code.
- For hover, use `TypeCheckResult::type_at(table, id, position)`.
- For expected argument types in completion, take `type_at` of the callee and
  read `parameters[i]`; filter candidates with `accepts(parameter, candidate)`.
- For incomplete input, `expression_types` covers only nodes the parser kept.
- The main CLI is unchanged. Wiring these passes into it is still open.
