# Parser and AST design

## Strategy proposal

Recursive descent with explicit expression-precedence levels is a suitable candidate for phase 1. The handout permits LL(1)/LL(k) and LR(1)/LALR(1); it does not mandate a particular strategy. Finalize the choice only after checking the actual course grammar.

A complete B-Minor grammar cannot be extracted from these two PDFs alone. Page 11 presents a C grammar as a notation example and explicitly asks students to derive the B-Minor grammar themselves. The appendix teaches the notation. Neither should be copied as the target grammar.

## Work needed before calling the grammar complete

1. Obtain the course language definition and representative course examples.
2. Enumerate declarations, types, statements, expressions, function syntax, array syntax, and all supported literal forms.
3. Write a BNF or EBNF production for every syntactic form. Quote literal punctuation so braces, brackets, and choice symbols are distinguishable from EBNF notation.
4. Record precedence and associativity for every operator, including assignment, unary operators, calls, indexing, and any postfix operators the course language defines.
5. Check every named nonterminal has a definition and every terminal has a lexical rule.
6. Analyze direct and indirect left recursion; remove it for recursive descent.
7. Calculate FIRST and FOLLOW information, including nullable productions, and document predictive conflicts or the bounded lookahead used to resolve them.
8. Resolve ambiguity explicitly, such as the ownership of an `else` if the language has it.
9. Match each implemented parsing function to the grammar and test both accepted and rejected forms.

Repetition is often useful when removing left recursion at a binary-expression level. That syntactic rewrite must preserve the intended AST associativity. Right-associative operators require their own handling. Do not claim the entire grammar is LL(1) merely because its expression rules have no direct left recursion.

## AST contract from page 12

Every node must retain the line and column of its first token. Carrying the filename and a full source span as well is a proposed convenience, not an additional quoted requirement.

Every node must have a field for type information. It may be null in phase 1. A nullable annotation is not an instruction to implement a type checker.

Literals and identifiers are leaves. Internal nodes describe syntax; the handout names `CallExpr`, `FuncDecl`, `IfStmt`, `BinaryExpr`, and `ReturnStmt` as examples. Add other node kinds based on the actual language grammar rather than limiting the parser to these examples.

Keep function declarations' name tokens and call expressions' callee nodes accessible to the highlighter. Record source spans at construction time, including the beginning of an entire expression, rather than approximating positions during rendering.

Tree ownership should be explicit. For a C++ implementation, unique ownership of child nodes is a reasonable design candidate. Use the representation that the student can explain and extend in subsequent phases.

## Panic-mode recovery from page 13

Report an unexpected token with its location and the expected syntactic category. Skip input until a synchronization point appropriate to the current context; the handout suggests semicolon, closing brace, `if`, and `return`.

Specify whether a synchronization token is consumed. In particular, a closing brace belonging to the enclosing block should remain available to that block's parser. At top level, a stray closing brace still needs a path that advances the parser.

Every parser loop needs a progress guarantee: consume input, complete a construct, or return control to an enclosing parser. Recovering repeatedly at the same token can otherwise cause an infinite loop. Reaching EOF must end recovery.

Preserve valid later declarations and statements after errors. The highlighter should fall back to lexical categories for source regions with no usable AST. An optional error-node representation can preserve damaged regions, but the handout does not prescribe one.

## Phase boundary

Recognizing that a token is the name in a function declaration or the callee of a syntactic call does not require a symbol table. Resolving arbitrary identifiers to declarations or proving their types does. Keep that semantic work for later phases.
