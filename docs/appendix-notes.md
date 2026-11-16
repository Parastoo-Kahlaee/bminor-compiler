# Using the EBNF appendix

`ضمیمه 1.pdf` is an introductory chapter about describing syntax. Its examples illustrate notation rather than the B-Minor language. The handout refers students to this appendix for help documenting a grammar; it does not ask for the chapter's exercises to be implemented as compiler features.

## Notation relevant to this project

| Concept | Meaning | Appendix |
| --- | --- | --- |
| Named rule | A left-hand name is defined by a right-hand description | 2–3 |
| Sequence | Items must appear in order | 2 |
| Choice | Select one alternative separated by `\|` | 2 |
| Option | Square brackets mean zero or one occurrence | 2 |
| Repetition | Braces mean zero or more occurrences | 2 |
| Literal metacharacters | The chapter boxes a character when it stands for itself | 2–3 |
| Matching/derivation | A valid string must match the rule completely | 3–6 |
| Equivalence | Two descriptions must classify every input the same way | 6–8 |
| Syntax and semantics | Syntax describes form; meaning and context are separate | 8–11 |
| Syntax charts | A graphical presentation of the same grammar information | 11–13 |
| Recursion | Needed for nested structures beyond flat repetition | 14–16 |

For a Markdown grammar, quoted terminals are a practical substitute for the chapter's boxed literal characters. State that convention explicitly, especially for B-Minor's braces and brackets.

## Lessons for the B-Minor grammar

An optional item followed only by repetition can accidentally admit empty input. Check minimum lengths and empty alternatives deliberately. The chapter's integer examples on pages 6–8 demonstrate this problem.

A comma-separated list normally needs one required item followed by zero or more separator/item pairs. An optional whole list and an optional item inside a repeated list recognize different languages. Use accepted and rejected edge cases to verify the intended production.

Do not simplify two productions merely because they accept the same few examples. Look for a smallest counterexample, including the empty string, missing separators, doubled separators, and trailing separators. Equivalence requires agreement for all strings.

Recursive productions need a finite base case. Check direct and indirect left recursion separately when choosing recursive descent: a language can require recursive nesting without requiring a left-recursive parser rule.

Distinguish grammar checks from semantic checks. Recognizing a syntactic expression belongs in phase 1. Resolving names and checking types belong in later phases, except that the AST reserves a nullable type field for them.

The appendix uses examples involving Python, signed integers, sets, scientific notation, and trains. Those examples add no B-Minor keywords, numeric formats, set literals, or other language features to this project's requirements.
