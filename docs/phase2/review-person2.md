# Review checklist for Person 2

**Status: pending.** No Person 2 type-checking implementation is present in the
base repository. This checklist is preparation for a review, not a completed
review or a claim that the team has agreed to the proposed interfaces.

When a branch or PR is available, record its revision, commands run, findings,
and follow-up decisions here. Review changes in the repository under the
reviewer's own account.

## Type and name integration

- [ ] Uses resolver symbol IDs rather than finding declarations by text alone.
- [ ] Checks all retained prototype/definition signatures for compatibility.
- [ ] Uses the declaration visible at each call site when signatures differ.
- [ ] Keeps scalar, array, and function types structurally distinct.
- [ ] Computes expression annotations without breaking the borrowed AST views.
- [ ] Applies every operator's actual B-Minor rule, with no implicit conversion.
- [ ] Checks lvalues, argument counts/types, return types, arrays, and boolean conditions.

## Recovery and flow analysis

- [ ] Undefined-name nodes receive an error/unknown type without repetitive cascades.
- [ ] Independent valid expressions continue to be checked after an error.
- [ ] A write-only reference does not count as a read.
- [ ] Initialization state is tracked per program point and symbol ID.
- [ ] Self-initialization, one-sided branches, both-sided branches, and zero-trip loops are tested.
- [ ] Global/array default initialization and initialized parameters are respected.
- [ ] Warnings and info are not converted into fatal semantic errors.

## Required review evidence

- [ ] Run the original and new suites, including sanitizer checks.
- [ ] Exercise the prototype, shadowing, and array cases from `testing.md` with the integrated checker.
- [ ] Review at least one valid and one invalid test for each new rule.
- [ ] Confirm documentation matches actual supported behavior and limitations.
- [ ] Record actionable findings with file locations and reproducible input.
- [ ] Recheck fixes at their final revision before marking findings resolved.
