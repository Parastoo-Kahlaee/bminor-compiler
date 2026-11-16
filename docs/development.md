# Development history plan

## Rules verified on pages 17–18

- Keep one continuing repository through phases 1, 2, and 3.
- Keep the source under GitHub or GitLab version control from the beginning of development.
- Use a private repository and ensure the examiner can access it throughout the presentation, consistent with the requested private setup.
- Record regular, meaningful, descriptive commits during development.
- Phase 1 requires at least 10 meaningful commits.
- Spread commits over the real development period so the history reflects natural progress.
- Generic messages such as `fix`, `changes`, `final`, and `update`, and commits containing many unrelated files, are not treated as meaningful evidence.
- A tag such as `phase1-final` at the end of a phase is suggested, not required.
- Deleting history, replacing the repository midway, suddenly importing a large untracked implementation, or unusually rewriting history can trigger closer review.

Comments and commit messages must be in English, as requested by the user. No backdating, fabricated work sessions, empty milestone commits, or claims of individual authorship should be used to imitate a development history.

## Candidate implementation milestones

These are future work items, not existing commits. Commit each coherent change when that work is actually done and verified. The count below does not establish compliance with the course's timing rule.

| Milestone | Candidate English commit message | Evidence before committing |
| --- | --- | --- |
| 1 | Record the course B-Minor language rules and phase one scope | Course definition identified; missing rules resolved |
| 2 | Add the C++ build and shared source location model | Small build succeeds; position convention documented |
| 3 | Scan identifiers, keywords, and decimal literals | Exact kind, lexeme, priority, and position checks |
| 4 | Recognize operators, delimiters, comments, and whitespace | All accepted spellings and maximal-munch cases checked |
| 5 | Handle escaped literals and recover from lexical errors | Valid literals and multiple malformed-input cases checked |
| 6 | Define the B-Minor grammar and AST node model | Grammar coverage, recursion analysis, and node metadata reviewed |
| 7 | Parse expressions with the required precedence | Independent tree-shape expectations pass |
| 8 | Parse declarations, functions, and statements | All supported forms covered by valid/invalid cases |
| 9 | Recover from syntax errors at documented boundaries | Later valid constructs survive; progress checks pass |
| 10 | Classify syntax colors using AST declaration and call roles | Function-name and variable-name checks pass |
| 11 | Render ANSI source with the required colors and styles | Source-fidelity and palette checks pass |
| 12 | Export standalone HTML with escaped source and embedded CSS | Browser and text-preservation checks pass |
| 13 | Document build steps, verification results, and examination examples | Instructions tested against the final revision |

The initial analysis commit in this workspace records documentation only. It must not be presented as completed implementation milestones. Do not create a final phase tag until the implementation and checks are actually complete.

## Remote status

Requested repository name: `Parastoo-Kahlaee/bminor-compiler`.

The user created this empty repository after the integration's creation request was denied. The connected GitHub account has push access, and repository metadata confirms private visibility. This workspace's existing history will be pushed to that remote without rewriting it.

Examiner access still requires the examiner's GitHub username. No invitations have been sent.
