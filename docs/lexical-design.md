# Lexical specification checklist

This is a design checklist, not the completed formal token specification required for submission. The course language definition is needed to fill in the complete keyword/operator sets and literal details.

## Information verified in the handout

The table on page 8 includes all of the following categories:

| Category | Verified rule or examples | Information still needed |
| --- | --- | --- |
| Keywords | Finite set; examples `array`, `if`, `return`; keyword match takes priority over an equal-length identifier match | Complete keyword set |
| Identifiers | `[a-zA-Z_][a-zA-Z0-9_]*` | Any course-specific length restriction |
| Integer literals | Decimal signed integers; examples `42`, `0`, `123` | Sign tokenization, limits, leading-zero rules |
| Boolean literals | `true`, `false` | No additional spellings are supplied |
| String literals | Double quoted, with escape handling; example `"hello\n"` | Full escape set, raw-newline and length rules |
| Character literals | Single ASCII character or escape; examples `'a'`, `'\n'` | Full escape set and error boundaries |
| Operators | Examples `+`, `<=`, `==`, `&&`; longest match required | Complete operator set |
| Delimiters | Examples `{`, `(`, `;`, `,`, `:` | Complete delimiter set |
| Single-line comments | Begin with `//`, continue to end of line | Behavior at line-ending variants should be documented |
| Block comments | Begin with `/*`, end with `*/` | Nesting policy is not supplied |
| Whitespace | Spaces, tabs, newlines; tracked for source locations | Explicit line-ending and column policy |
| Invalid input | `INVALID` for each unknown character; report unterminated strings and block comments | Invalid escape and malformed literal recovery policy |

The completed lexical document should express each accepted category formally, including delimiters and multi-character operators. A list of examples alone is insufficient.

## Proposed implementation structure

A handwritten state-based lexer is permitted by page 7 and avoids requiring a generator. Keep a single source buffer, a cursor, and a source-location tracker. Token spans should refer back to that buffer so the lexeme can be recovered exactly.

Each token needs a kind, exact lexeme or source span, filename, starting line, and starting column. Adding byte offsets and end positions is useful for rendering and diagnostics; the handout does not explicitly require those extra fields.

Recognize the longest possible identifier before consulting the complete keyword and boolean tables. For example, the keyword `return` must not cause `returnValue` to be split. Prefer the longest accepted operator, and recognize comment openers before treating their slash as an arithmetic operator. Explicitly document any remaining ties.

Keep comments and whitespace available to the renderer even if the parser ignores them. Source spans over the original buffer let the parser operate on significant tokens while the highlighter preserves the full source.

Do not convert numeric literals to machine integers merely to identify tokens. Lexical recognition and later numeric-range validation are different operations. Keep any range checks tied to the actual language definition and phase requirements.

## Recovery obligations

An invalid-character path must report a diagnostic and advance past the character. An unterminated literal or comment must report its opening location and terminate or recover according to a documented rule; it must not enter a loop or crash. Lexical errors must not prevent the rest of the usable input from being analyzed.

For each scanning loop, identify what advances the cursor and what ends the loop. Test EOF in every state, including after an escape introducer and inside a comment. Establish and test one convention for tabs, CRLF, LF, and non-ASCII input before relying on source columns.

Do not assume a byte equals a character when promising one invalid token per unknown character. Either use the course's defined ASCII input model or define how UTF-8 is decoded and diagnosed.

## Required evidence

Prepare expected token records for every category, every operator spelling, keyword-prefix identifiers, adjacent operators, escaped quotes, comments containing punctuation, and several errors in the same source. Compare exact lexemes and locations, not just token counts. Include valid input after each recoverable error.
