# Highlighting and output rules

## Exact color categories from page 14

The following color names and styles are transcribed from the image-based table in the handout. No hexadecimal palette is supplied there.

| Token / AST category | Suggested color and style | Role |
| --- | --- | --- |
| Keywords (`if`, `return`, `function`, …) | Bold blue | Structural markers |
| Type names (`integer`, `boolean`, `char`, `string`) | Teal / cyan | Type syntax |
| Variable identifiers | White / default | Neutral base |
| Function names | Yellow / gold | Callable distinction |
| Integer literals | Orange | Numeric values |
| String and character literals | Warm green | Text data |
| Boolean literals | Orange | Constant values |
| Operators | Light gray | Low visual weight |
| Comments | Dim gray, italic | Non-executable text |
| Errors / invalid tokens | Red underline | Error feedback |

Choose and document concrete color values as an implementation decision. A dark background is a reasonable choice for the white/default identifier category. Delimiters are not assigned their own table row; document their chosen neutral treatment.

## AST-aware classification is mandatory

Page 13 initially mentions tokens as sufficient in simpler cases, but the boxed instruction on page 14 explicitly requires AST-level highlighting. A regex-only or token-only renderer does not satisfy the stated requirement.

Build the lexical baseline from the actual token stream. Walk the AST and apply function-name roles to the declaration-name token and syntactic callees as appropriate. Leave ordinary variable identifiers at the default color. Preserve these roles by source span or token identity, not by coloring every occurrence of the same spelling globally.

A same-spelling identifier in a variable context must not become gold merely because the name also appeared in a function declaration. A comment or string that contains a function name is still a comment or string. These are useful checks that highlighting actually uses syntax.

Error styling must take precedence over any ordinary category assigned to the same damaged token. The handout calls for red-underlined errors but does not prescribe the exact span of a parser diagnostic. State that policy and test it.

## ANSI output

Insert ANSI escapes around source spans and reset styling after each styled span. Use bold for keywords, italic for comments, and red plus underline for errors. Orange and gold require a suitable extended palette or true-color sequences; document the terminal support expected.

Removing only the emitted ANSI formatting must reproduce the original source exactly. Whitespace, comments, indentation, and final-newline presence are part of this check. Avoid interleaving diagnostics with source on standard output; standard error is a reasonable implementation choice for diagnostics.

## HTML/CSS output

Generate a standalone HTML document with a `pre` block and embedded CSS. Use span classes for token/AST categories, as suggested on pages 14–15. The file must render without JavaScript or a network connection.

Escape source text before placing it in HTML text nodes. Escape at least ampersand and angle brackets; do not put arbitrary source text into attributes. Escape any displayed filename or diagnostic text as well. Read back the `pre` text and compare it with the source under the documented HTML line-ending policy.

Opening `<pre>` directly before source content avoids accidentally adding a leading display newline. HTML parsers normalize some line endings and have special handling for a first newline in `pre`; tests should cover these cases explicitly. ANSI can retain byte-exact line endings even when HTML has a documented browser text normalization.

Include examples containing `<`, `>`, `&`, quotes, and text resembling HTML tags. The visible code should remain code, and no source content should become markup.

## Format decision

The introductory phase statement permits at least one output format. The later rubric lists ANSI and HTML/CSS together. Implementing both is the recommended target for complete evidence against that rubric; it is a project decision, not a claim that the introductory sentence requires both.
