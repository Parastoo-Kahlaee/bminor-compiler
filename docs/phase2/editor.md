# Person 3: IntelliSense and CLI integration

## Commands and demos

Build with `make`; all existing Phase 1 modes keep their syntax-only behavior,
including `--check`, `--ast`, token dumps, ANSI highlighting and HTML export.
Use the new commands for the full semantic pipeline:

```sh
build/bminor --semantic-check examples/phase2_editor.bminor
build/bminor --diagnostics examples/phase2_editor.bminor
build/bminor --complete 5 13 examples/phase2_editor.bminor
build/bminor --hover 5 13 examples/phase2_editor.bminor
build/bminor --complete 4 15 examples/phase2_editor_incomplete.bminor
build/bminor --diagnostics -o build/diagnostics.json examples/phase2_type_errors.bminor
```

The complete demo ranks the local boolean `count` ahead of incompatible values
for `consume`'s boolean parameter. Hover reports that same local symbol ID and
its declaration on line 4; hovering line 1, column 1 selects the distinct global
integer. The incomplete demo still suggests `count` for the prefix `co`.
It returns status 1 because the source is unfinished, while emitting useful JSON.

All commands accept `-` for stdin. JSON modes support `-o FILE` and `-o -`.
Check modes print diagnostics to stderr and have no output file. Editor modes
put JSON on stdout and source diagnostics on stderr; `--diagnostics` puts only
the diagnostic JSON on stdout. A file output cannot overwrite the input, including
an equivalent path or hard link. Multiple output modes are rejected.

Exit status is 0 without errors (including warning/info-only input), 1 for source
errors with recovered results where available, and 2 for command, position, or I/O
errors. Consumers should parse editor JSON even when the status is 1.

## Position and identity contract

Line and column are positive, one-based **byte** coordinates. Tabs count as one
column; CRLF and CR each count as one newline. EOF is a valid insertion position.
Out-of-range coordinates are rejected before semantic processing. This API is
not an LSP server and does not use UTF-16 columns.

`editor.hpp` consumes the same live AST-derived `ResolutionResult` and
`TypeCheckResult` used by semantic checking. Keep the AST alive and unchanged.
It uses `scope_at`, `visible_symbols`, `declaration_at`, `symbol_at`, and the real
Person 2 `type_at`/structural `accepts` APIs. No alternate symbol table or type
checker is maintained. IDs identify a single parse and are not persistent.

Completion returns only symbols visible at the cursor, excluding declarations
after the cursor, hidden outer names, and sibling scopes. It filters a
case-sensitive identifier prefix and returns the whole identifier's replacement
span (including any suffix after the cursor). Ordering is deterministic:
compatible parameter type first, exact prefix match next, nearest lexical scope
next, then alphabetical name. Incompatible symbols remain available at lower rank.
Unknown/error types never gain a compatibility bonus.

Type positions after a declaration colon or an array type's `]` offer `array`,
`function`, `integer`, `boolean`, `char`, and `string`. A function return position
offers the four scalar types plus `void`, following the parser grammar.
Comments and string/character literals suppress completion, including unfinished
comments and literals. Nested calls track their own argument numbers; commas in
nested delimiters do not advance the outer call's parameter.

Hover selects the resolver's exact identifier binding, including declaration
names. It returns name, kind, structural type, function signature when relevant,
and the applicable declaration site. A later prototype does not replace the
signature visible at an earlier call. Unresolved identifiers, punctuation,
rejected duplicate names, and discarded syntax return `null`.

## Recovery and limitations

At EOF the parser now retains unterminated blocks, their function declarations,
and their valid children while still reporting missing braces. A recovered block
has `Node::open_ended`; only its corresponding scope includes the EOF insertion
position. Closed scopes remain half-open and never leak locals after `}`.

An unfinished expression may still be discarded by normal parser recovery.
Completion supplements the recovered AST with lexer-token context for prefix,
type positions, delimiters and direct identifier callees; symbol visibility and
parameter types still come exclusively from the semantic results. Thus unfinished
calls and statements can use earlier valid local declarations. No guessed symbols
are invented for malformed declarations or discarded function headers.

Expected argument types currently support direct identifier callees. Grouped,
indexed or returned callees and nested group/index subexpressions do not infer an
expected type. The system does not implement fuzzy matching, member completion,
snippet insertion, an editor UI, or incremental reparsing. Hover deliberately
does not guess bindings for identifiers lost during recovery.

## Machine-readable output

`--diagnostics` returns an array sorted stably by file, line and column. Each item
has `severity` (`error`, `warning`, `info`), `message`, `file`, `line`, `column`,
`length` (bytes), `stage`, and `code`. Optional `related` is a declaration span
with file, line, column, and length. Zero-length EOF diagnostics are valid.
Lexer/parser messages retain their stage and receive `lexer-error`/`parser-error`
codes; resolver, type, and flow diagnostics retain their original stable codes.
JSON escaping is separate from the Phase 1 token display escaping, supports all
control bytes, and preserves UTF-8 filenames.

`--complete` returns `context` (`expression`, `argument`, `type`, or `none`),
`prefix`, `replacement` (file, line, column, length), nullable `expected_type`, and
`items`. Items contain name, kind, type, nullable symbol_id, matches_expected,
and scope_distance. Type-name suggestions have no symbol ID.

`--hover` returns `null` or an object with symbol_id, name, kind, type, nullable
signature, and declaration (file, line, column).

## Validation and review

```sh
make -j2 all test
make -j2 sanitize
```

`make test` includes the original lexer/parser/render suites, resolver and
type/flow suites, editor feature tests, and Python CLI acceptance tests. The
sanitizer target exercises the same commands against the instrumented executable.
The existing GCC/Clang CI matrix, absolute-build-directory job, and sanitizer job
pick up these tests through the Makefile. Set `PYTHON` if Python 3 has another name.

The CLI suite checks all five diagnostic stages together, warning/info status,
undefined-name cascade suppression, incomplete statements/calls/delimiters,
shadowed identity shared by hover/completion, type names, JSON escaping and Unicode
paths, option/position validation, input-file protection, and Phase 1 behavior.
Person 3 work was developed with Codex assistance. Team members should review and
understand the actual diff; commit history records implementation milestones,
not a claim about work spread across multiple days or completed teammate review.

## Follow-up debugging coverage

Completion now suppresses suggestions at a line comment's end before LF, CR,
or CRLF, and at an unterminated literal's end before a newline. Closed invalid
literals (such as a multi-character char literal) do not suppress completion
after their closing quote; escaped quotes do not falsely end a literal.
Delimiter recovery drops unfinished call/index frames when their enclosing
block closes, preventing a stale expected parameter type outside the block.

Regression tests exercise these boundaries through both the C++ API and CLI.
A fixed-seed sweep also checks 160 truncated/deleted/mutated inputs for bounded
replacement ranges, visible completion IDs, and exact hover bindings. The CLI
suite includes 48 additional malformed-input queries that must return parseable
JSON and a source status (0 or 1), including control and non-ASCII input bytes.

The follow-up run passed `make -j2 all test` and `make -j2 sanitize`: 104 C++
test groups (35 front-end, 31 resolver, 24 type/flow, 14 editor) and 91 CLI
invocations. These are regression checks, not a guarantee of bug-free input
handling beyond the documented supported contexts.
