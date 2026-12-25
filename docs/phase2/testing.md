# Tests and demonstration guide

## Automated checks

From the repository root:

```sh
make -j2 all test resolution-example
make -j2 sanitize
make -j2 BUILD=/tmp/bminor-phase2 CPPFLAGS=-DPHASE2_BUILD_CHECK=1 all test resolution-example
python3 tests/check_resolution_examples.py build/resolve-example
```

The first command runs **35 Phase 1 test groups and 30 symbol/resolution groups**.
The symbol suite includes 300 deterministic malformed inputs, mutations at each
character of a valid scoped program, and a 1,000-variable storage-growth case.
The example checker uses Python 3's standard library; the compiler and C++ tests
do not require Python. CI runs both GCC and Clang and the existing sanitizer job.

The 30 groups cover storage/lookup, source-order visibility, type metadata,
symbol fields, shadowing, duplicates, forward references, prototypes, recursion,
signature history, duplicate definitions, prototype parameter isolation, sibling
scopes, access modes, arrays, initialization metadata, declaration visibility
points, control statements, error continuation, parser recovery, position
queries, CRLF/tab positions, AST independence, malformed input, declaration
snapshots, local prototypes, parameter bounds, array writes, unresolved hover,
storage growth, and deterministic output. Several groups cover multiple cases.

## Demo 1: scopes, shadowing, references, and a prototype

The [AST and scope diagrams](diagrams.md) illustrate this example, with complete
text listings alongside the charts.

```sh
./build/resolve-example examples/phase2_scopes.bminor 9 15
```

Expected exit status: **0**.

- The three `value` declarations have different IDs: global integer, local
  integer, and nested boolean. Their reference lists remain separate.
- Shadowing warnings occur at `6:5` and `8:9`.
- `write_only` produces an informational diagnostic at `12:5`; assignment alone
  does not count as a read.
- The visible names at `9:15` are `main next value`, with only the innermost
  `value` retained.
- The identifier at `9:15` resolves to the boolean declared at `8:9`.
- `next` has two declarations, one symbol identity, and a recorded implementation.
  The earlier prototype enables the call; the body supports direct recursion.

Compare `5:11` (global `value`) and `11:16` (local integer `value`) to show how the
same spelling binds differently. Source coordinates use byte columns, not visual
tab stops.

## Demo 2: independent name errors

```sh
./build/resolve-example examples/phase2_resolution_errors.bminor
```

Expected exit status: **1**. There are exactly four name-resolution errors:

| Location | Error |
| --- | --- |
| `2:5` | `p` duplicates a parameter in the same function scope |
| `3:5` | `missing` is undefined |
| `3:15` | `also_missing` is undefined |
| `4:5` | `later` is called before any visible declaration |

`good` still has a read reference at `6:11`, showing that analysis continued.
In a disposable copy of the input, add `later: function void ();` before `main`:
the forward-call error should disappear, while the other three remain.

## Demo 3: recovery from syntax errors

```sh
./build/resolve-example examples/phase2_recovery.bminor
```

Expected exit status: **1**. Parser errors occur at `1:19` and `4:17`. The resolver
still binds `retained` in the later print statement and reports `missing` at
`5:21`. It does not interpret the discarded condition as a separate statement.

## Manual review checklist

- [ ] Run all three examples and check the locations, messages, and statuses.
- [ ] Explain why a nested declaration warns but a duplicate parameter/local errors.
- [ ] Explain why collecting a later function does not authorize an earlier call.
- [ ] Inspect read, write, and read-write records in the automated tests.
- [ ] Compare the symbol IDs returned by binding, cursor, and scope APIs.
- [ ] Verify Phase 1 `--tokens`, `--ast`, `--check`, ANSI, and HTML still work.
- [ ] After integration, run Person 2's compatibility/flow tests and Person 3's
  incomplete-source and output-format tests against these same interfaces.

The checkboxes are for a human demonstration/review session, not a claim that a
group presentation has already occurred. Machine-run results are summarized in
the contribution record.
