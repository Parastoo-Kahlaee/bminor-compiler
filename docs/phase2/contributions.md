# Person 1 work and validation record

## Baseline and scope

The base revision is `b84ce5ed1aedf4030b8d4cd9c516375dc640ebbc`. Its Phase 1
history is preserved. This change set covers the agreed Person 1 scope: symbol
storage, lexical scopes, declaration collection, name binding, reference/usage
tracking, source-position queries, name-related diagnostics, tests, and technical
documentation. It does not include work attributed to Persons 2 or 3.

## Reviewable work packages

| Commit | Change | Evidence |
| --- | --- | --- |
| `80f3dec` | Hierarchical symbol storage and position-aware queries | `symbol.hpp`, `symbol.cpp`, foundation tests and Makefile wiring |
| `d569e29` | Two-pass resolution, access tracking, diagnostics, teammate contracts | `resolver.hpp`, `resolver.cpp`, resolution tests, `interfaces.md` |
| `77796c2` | Runnable examples, additional regressions, CI example checks | `examples/phase2_*.bminor`, inspection driver, example checker and workflow |

The documentation update adds the design report, requirement mapping, testing
guide, review checklist, this record, and the README changes. Use the actual Git
history to inspect its revision and the full changes:

```sh
git log --oneline b84ce5e..HEAD
git log --format=fuller b84ce5e..HEAD
git diff --stat b84ce5e..HEAD
git log --oneline -- docs/phase2 README.md
```

Commit timestamps are the actual development times. Each member's ongoing
implementation, tests, documentation, and reviews during integration must remain
verifiable in the shared history. Counts and elapsed time alone are not a
substitute for the contribution evidence required by the assignment.

## Validation completed for the implementation

| Check | Result |
| --- | --- |
| GCC C++17 `make -j2 all test resolution-example` | Passed: 35 Phase 1 + 30 symbol/resolution groups |
| AddressSanitizer and UndefinedBehaviorSanitizer via `make -j2 sanitize` | Passed: both suites |
| Absolute `BUILD` path with custom `CPPFLAGS` | Passed: both suites and example build |
| `python3 tests/check_resolution_examples.py build/resolve-example` | Passed: expected diagnostics, query result, and exit statuses |
| Phase 1 tokens, AST, ANSI, HTML, valid checks, invalid exit status | Passed |
| `git diff --check` | Passed |
| Local Clang run | Unavailable: `clang++` is not installed; GCC/Clang checks remain configured in CI |

The random-input tests use fixed seeds for reproducibility. Tests for incomplete
input verify surviving AST structure; they do not claim that discarded function
bodies can be queried.

## Remaining collaboration actions

- Persons 2 and 3 review the interface contract and record any agreed changes.
- Person 1 reviews Person 2's actual implementation using `review-person2.md`.
  That implementation is not present at the base revision, so the review is
  pending rather than marked complete.
- Run the cross-component tests from `interfaces.md` once the type checker and
  IntelliSense front end are available.
- Each member records their own follow-up work and review findings under their
  own account; integration must preserve the original authorship.
