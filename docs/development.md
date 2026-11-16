# Development history

The private repository is [Parastoo-Kahlaee/bminor-compiler](https://github.com/Parastoo-Kahlaee/bminor-compiler). It was created empty by the user after the integration could not create repositories. Privacy and push access were verified before implementation was pushed.

## Handout rules, pages 17–18

Use one continuing repository across all three phases. Keep code in version control from the beginning, make regular descriptive commits, and provide at least 10 meaningful commits for phase 1. Generic messages and unrelated bulk uploads do not meet that standard. A final phase tag is suggested. The examiner must be able to access the private repository during presentation.

Comments and commit messages are in English. Changes were committed and pushed as they were implemented and checked. The history was not backdated, rewritten, padded with empty commits, or presented as proof of a longer period of individual work. All commits in this session reflect the actual work period; the count alone does not establish a multi-day history.

## Recorded changes before the documentation handoff

| Commit | Change |
| --- | --- |
| `389594d` | Record phase one requirements, grading rules, and development plan |
| `e62bf44` | Add the C++ build, token model, and source diagnostics |
| `5d7dbfa` | Scan B-Minor words, symbols, and comments with exact source positions |
| `c754269` | Handle quoted literals, length limits, and recoverable lexical errors |
| `bd5cf67` | Define the B-Minor grammar and AST with locations and nullable types |
| `c0425b5` | Parse expression precedence into source-located AST nodes |
| `b6570eb` | Parse B-Minor declarations, functions, arrays, and control statements |
| `a6f1d3d` | Recover at syntax boundaries while preserving later valid constructs |
| `fceda48` | Assign syntax colors from tokens and AST declaration and call roles |
| `c4c86f2` | Render ANSI syntax colors without changing the original source |
| `27a0df6` | Export standalone HTML with escaped source and the required palette |
| `f9faed8` | Add command-line inspection modes and representative phase one examples |
| `586cc3c` | Bound total AST depth and recover from oversized expression trees |
| `1794206` | Run phase one examples and compiler checks in GitHub Actions |

The documentation handoff follows these commits. Use `git log --oneline --reverse` to see the complete history. The `phase1-final` tag identifies the reviewed phase 1 handoff. Keep this repository and its history for phase 2 rather than importing the result into a new repository.

No examiner invitation was sent because no examiner username was provided. Arrange that access before the examination. The examination also requires the student to explain and modify the actual code; commits are only one part of the evidence.
