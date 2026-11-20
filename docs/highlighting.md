# Highlighting and output rules

## Palette from handout page 14

The handout gives color names and styles rather than RGB values. The following concrete palette implements those suggestions and is shared by ANSI and HTML through `style_info` in `src/highlight.cpp`.

| Token / AST category | Handout suggestion | Implemented color/style |
| --- | --- | --- |
| Keywords | Bold blue | `#569cd6`, bold |
| Type names | Teal / cyan | `#4ec9b0` |
| Variable identifiers | White / default | `#f4f4f4` |
| Function names | Yellow / gold | `#dcdcaa` |
| Integer literals | Orange | `#e99b56` |
| String and character literals | Warm green | `#a5c98a` |
| Boolean literals | Orange | `#e99b56` |
| Operators | Light gray | `#d4d4d4` |
| Comments | Dim gray, italic | `#808080`, italic |
| Errors / invalid tokens | Red underline | `#f44747`, underline |

The background is `#1e1e1e`. Delimiters and whitespace use the default color. `void` uses the type style; `array` and `function` use the keyword style. Comments and strings retain their own styles even when their text contains keyword or function spellings.

## AST-aware roles

The boxed requirement on page 14 makes AST-level coloring mandatory. The implementation starts with token categories, then visits the AST. A `FuncDecl` marks its identifier child as a function name. A `CallExpr` marks an identifier callee, including one wrapped in grouping parentheses. Roles are applied by source offset, not by a global set of spellings.

An ordinary variable called `foo` stays white even if another occurrence of `foo` is a function declaration or call. A string containing `foo()` stays green. `examples/name_roles.bminor` demonstrates these cases. The tests inspect the assigned styles directly.

This is syntactic classification, not symbol resolution. For a complex callee such as an indexed expression, phase 1 does not infer which underlying variable is callable. That distinction belongs to later semantic work.

Diagnostics are applied last so errors override ordinary styles. The offending significant token receives the error style. For an EOF diagnostic, the last significant token is underlined because EOF has no visible characters. Damaged regions without AST nodes retain lexical highlighting.

## ANSI

`src/ansi.cpp` emits true-color foreground and dark-background SGR sequences around the original token lexemes. Bold, italic, and underline flags match the table. Styles reset between tokens and at the end of output; no source newline is added.

A terminal with 24-bit color and italic support is recommended. Terminal font support can affect italics. Removing emitted formatting recovers the exact original bytes, including CRLF, tabs, comments, blank lines, and a missing final newline. Diagnostics use standard error so they do not alter rendered source on standard output.

## HTML/CSS

`src/html.cpp` creates one HTML document with embedded CSS and a `pre`/`code` block. It needs no JavaScript or external assets. Classes are `kw`, `type`, `fn`, `num`, `str`, `op`, `comment`, and `error`.

Source text and the filename are HTML-escaped. Ampersands, angle brackets, quotes, and apostrophes cannot become source-supplied markup. Carriage returns are encoded as character references so HTML parsing preserves them in `textContent`. The `code` element inside `pre` also preserves a leading source newline that HTML would otherwise strip immediately after `pre`.

HTML displays raw NUL bytes as `␀` so they remain visible in the browser. A NUL token diagnosed by the lexer uses the red underline. The lexer and ANSI renderer retain the original byte.

Chromium checks compare the displayed code's text content with the original source, including a leading newline, CRLF, tabs, and a missing final newline. CSS checks verify the actual computed colors, bold keywords, italic comments, and underlined errors with page JavaScript disabled and the browser offline.

## Output-format decision

Page 7 permits at least one listed format, while the rubric on pages 15–16 refers to ANSI and HTML/CSS together. This implementation provides both.
