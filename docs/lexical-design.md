# Formal lexical rules

The lexer is handwritten in C++ (`src/lexer.cpp`). The baseline is [Douglas Thain's textbook B-Minor, Appendix B](https://dthain.github.io/books/compiler/chapterB.pdf), selected by the user. The handout's page 8 token table supplies the required categories.

## Alphabet and notation

Use ASCII for identifiers and literal contents. Comments may retain arbitrary source bytes. In the expressions below, juxtaposition means concatenation, `|` means choice, `*` means zero or more repetitions, and `+` means one or more. Quoted strings stand for literal source text. Finite spelling sets are formal definitions of regular languages as well.

Define `LETTER = [A-Za-z_]`, `DIGIT = [0-9]`, and `WS = [ \t\r\n]`. A line ends at CR, LF, CRLF, or EOF. Token spans are half-open byte ranges; locations start at line 1, column 1. A tab counts as one source column. CRLF counts as one line break; lone CR and LF also start a new line.

## Complete categories

| Category | Formal definition |
| --- | --- |
| Identifier | `LETTER (LETTER \| DIGIT)*`, maximum 256 characters |
| Structural/reserved keywords | Exact set: `array boolean char else for function if integer print return string void while` |
| Boolean literal | Exact set: `true false` |
| Integer literal | `DIGIT+` |
| String literal | A double quote, zero to 256 string units, then a double quote |
| Character literal | A single quote, exactly one character unit, then a single quote |
| Operator | Exact set: `+ - * / % ^ ! ++ -- < <= > >= == != && \|\| =` |
| Delimiter | Exact set: `( ) { } [ ] ; , :` |
| Whitespace | `WS+` |
| Line comment | `//` followed by zero or more bytes other than CR or LF |
| Block comment | `/*` followed by the shortest byte sequence ending in `*/`; comments do not nest |
| Invalid input | One otherwise unrecognized character, or one malformed/oversized lexeme described below |
| EOF | A zero-length token at the end of the source; not a consumed character |

`true` and `false` are reserved spellings but produce boolean-literal tokens, which receive the required orange style. The other reserved words have distinct token kinds. `while` is reserved by the textbook but has no statement production in baseline B-Minor.

A string unit is either an unescaped ASCII character other than double quote, backslash, CR, LF, or raw NUL, or an escape. A character unit uses the same rule with single quote as its delimiter. Formally, an escape is a backslash followed by one ASCII character other than CR, LF, or raw NUL. Thus both literal categories have regular definitions using these finite character sets; their bounded lengths do not change regularity.

The textbook gives `\n` and `\0` special meanings and permits a backslash before another character to stand for that character. Accordingly, the scanner accepts `\q`, for example; it is not an invalid escape in this baseline. The lexer keeps the raw spelling instead of decoding or evaluating literals. Decoded length is counted by units: an escape counts as one character.

Integer signs are separate operators, with unary minus handled by the parser. This prevents `x-2` from becoming an identifier followed by a signed token and matches the textbook's unary-negation syntax. Decimal digit sequences are retained without converting to a machine integer. Numeric range, constant-expression rules, and types are deferred to semantic analysis. Hexadecimal, binary, floating-point, and scientific literals are not added.

## Longest match and priority

1. Consume a complete identifier spelling, then check exact reserved-word and boolean tables. `return` is a keyword; `returnValue` is one identifier.
2. Consume all consecutive decimal digits for an integer.
3. Recognize `//` and `/*` before the single slash operator.
4. Test two-character operators before one-character operators. `<=` stays one token; `+++` becomes `++` followed by `+`.
5. Within quotes or comments, process only that construct's closing/escape rules. Operator-like text there does not produce operators.

Every scan iteration consumes input. Each token stores its kind, exact source lexeme, filename, line and column, plus an end position and byte offsets. Whitespace and comments remain in the token stream; the parser skips them. Concatenating all lexemes, excluding the zero-length EOF, recovers the input exactly.

## Invalid input and recovery

Unknown characters produce `Invalid` tokens and diagnostics, then scanning resumes. A well-formed non-ASCII UTF-8 codepoint outside comments/literals is treated as one unknown character. Malformed UTF-8 is diagnosed byte by byte. Positions remain byte-based.

A closed literal with invalid ASCII content, the wrong character-unit count, or excessive length becomes one invalid token. An identifier longer than 256 characters also becomes one invalid token. An unterminated quoted literal ends before the next raw newline or EOF, allowing the next line to be scanned. An unterminated block comment consumes through EOF and reports the opening location. Each diagnostic retains the malformed span and its first location.

The test suite checks exact lexemes and positions, keyword prefixes, maximal munch, line endings, length boundaries, escapes, embedded NUL, malformed literals, and continuation after errors.
