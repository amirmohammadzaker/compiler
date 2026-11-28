# B-Minor phase 1 language reference

The phase 1 course project specifies a B-Minor compiler front end and syntax highlighter. The language reference is Appendix B of Douglas Thain's *Introduction to Compilers and Language Design*, second edition, printed pages 221–226. Chapter 6 describes the AST and the top-level declaration sequence.

## Lexical rules

These regular expressions operate on bytes and are matched at the current offset. Angle-bracketed names are substituted as grouped subpatterns.

~~~text
keyword    = array|boolean|char|else|for|function|if|integer|print|return|string|void|while
boolean    = true|false
word       = [A-Za-z_][A-Za-z_0-9]*
identifier = [A-Za-z_][A-Za-z_0-9]{0,255}
integer    = [0-9]+
escape     = \\[\x01-\x09\x0B-\x0C\x0E-\x7F]
char-byte  = [\x01-\x09\x0B-\x0C\x0E-\x26\x28-\x5B\x5D-\x7F]
str-byte   = [\x01-\x09\x0B-\x0C\x0E-\x21\x23-\x5B\x5D-\x7F]
character  = '(?:<char-byte>|<escape>)'
string     = "(?:<str-byte>|<escape>){0,256}"
operator   = \+\+|--|<=|>=|==|!=|&&|\|\||[+*/%^!<>=-]
delimiter  = [()\[\]{},:;]
whitespace = [\x09\x0A\x0D\x20]+
line-comment  = //[^\r\n]*
block-comment = /\*(?:(?!\*/)[\x00-\xFF])*\*/
~~~

Choose the longest spelling. For example, a complete `returnValue` is an identifier, `return` is a keyword, and `<=` is one operator. Match the complete `word` before testing keyword, boolean, and identifier in that order. An overlength word is one `INVALID` token. Recognize comment openers before `/`; the block pattern closes at the first `*/`.

A backslash escape counts as one character. `\n` denotes a line feed, `\0` denotes a null, and other escapes denote the following byte. Retain the raw spelling for display. The minus sign is its own token, and the signed 64-bit value range belongs to semantic analysis. Whitespace and comments stay available for presentation. CRLF advances one line and a tab advances one source column.

Emit an `INVALID` token and a diagnostic when a quoted literal is malformed, too long, or unterminated. An unterminated quote ends at a newline or EOF. An unterminated block comment consumes through EOF. Any other unmatched byte becomes one `INVALID` token. At the end, emit a zero-length `EOF` token. Every token stores its source file, line, column, and raw lexeme.

## Grammar

Braces denote repetition and square brackets denote an optional production. Quoted symbols are literal tokens. `identifier`, `integer-literal`, `boolean-literal`, `character-literal`, `string-literal`, and `EOF` name token categories.

```ebnf
program          = { top-declaration } EOF ;
top-declaration  = identifier ':' ( variable-tail | function-tail ) ;
local-declaration = identifier ':' variable-tail ;
variable-tail    = variable-type [ '=' initializer ] ';' ;
variable-type    = atomic-type | 'array' '[' expression ']' variable-type ;
atomic-type      = 'integer' | 'boolean' | 'char' | 'string' ;
function-tail    = 'function' return-type '(' [ parameters ] ')'
                   ( ';' | '=' block ) ;
return-type      = atomic-type | 'void' ;
parameters       = parameter { ',' parameter } ;
parameter        = identifier ':' parameter-type ;
parameter-type   = atomic-type | 'array' '[' [ expression ] ']' parameter-type ;
initializer      = expression | '{' initializer { ',' initializer } '}' ;

block            = '{' { statement } '}' ;
statement        = block | local-declaration | if-statement | for-statement
                 | 'print' expression-list ';' | 'return' [ expression ] ';'
                 | expression ';' ;
if-statement     = 'if' '(' expression ')' statement [ 'else' statement ] ;
for-statement    = 'for' '(' [ expression ] ';' [ expression ] ';'
                   [ expression ] ')' statement ;
expression-list  = expression { ',' expression } ;

expression       = assignment ;
assignment       = logical-or [ '=' assignment ] ;
logical-or       = logical-and { '||' logical-and } ;
logical-and      = equality { '&&' equality } ;
equality         = comparison { ( '==' | '!=' ) comparison } ;
comparison       = addition { ( '<' | '<=' | '>' | '>=' ) addition } ;
addition         = multiplication { ( '+' | '-' ) multiplication } ;
multiplication   = power { ( '*' | '/' | '%' ) power } ;
power            = prefix [ '^' power ] ;
prefix           = ( '-' | '!' ) prefix | postfix ;
postfix          = primary { '[' expression ']' | '(' [ expression-list ] ')'
                           | '++' | '--' } ;
primary          = identifier | integer-literal | boolean-literal
                 | character-literal | string-literal | '(' expression ')' ;
```

## Parsing decisions

- Attach `else` to the nearest unmatched `if`. Keep `while` reserved because Appendix B.2 lists it and provide no `while` statement production because Appendix B.5 excludes that statement.
- Appendix B.4 places logical operators in one row and comparisons in one row while referring to C precedence. This implementation follows C's ordering within those rows: `&&` binds above `||` and relational comparisons above equality. The book places prefix negation and logical not above exponentiation. Right-associative exponentiation is a design choice for this implementation.
- Accept expression-valued array sizes, optional `for` clauses, and a bare `return`. Defer value range, constant initializers, argument and return types, assignability, and the entry-point requirement to semantic analysis. The parser can consequently handle source fragments for highlighting.
- The parser uses predictive LL(k) decisions, usually with one token. It looks ahead two tokens when a local declaration shares an identifier prefix with an expression. It uses explicit stacks for statement bodies, initializer lists, and expression groups and operators. Array types are built iteratively. The AST stores expressions, types, and statements in flat ownership lists so visiting and freeing deeply nested trees takes no recursive calls proportional to the depth.
- Recovery synchronizes at semicolons, closing braces, and recognizable statement or declaration starts. After a complete statement, a missing semicolon can be inserted before a recognized statement start, including an expression on the next line. Before `identifier ':' 'function'` inside a block, report the missing closing brace and resume with that function at file scope. When an `else` interrupts a block, close the intervening blocks and attach it to the nearest pending `if` awaiting its first body. Missing delimiters have no source token to underline.

### FIRST/FOLLOW and lookahead

The expression FIRST set `E` contains identifier, the four literal kinds, `(`, `-`, and `!`. The variable-type FIRST set `T` contains `integer`, `boolean`, `char`, `string`, and `array`. The statement FIRST set `S` contains `E` plus `{`, `if`, `for`, `print`, and `return`. At each optional or repeated production, compare the tokens that begin another item with the tokens that can follow the construct in that context.

| Decision | FIRST of the continuation | FOLLOW at this position |
| --- | --- | --- |
| Another file-scope declaration | identifier | EOF |
| Another statement in a block | S | closing brace |
| Initializer after a variable type | assignment sign | semicolon |
| Parameter list | identifier | closing parenthesis |
| Argument list | E | closing parenthesis |
| Unsized parameter array | E for a present size | closing bracket |
| `return` value | E | semicolon |
| `for` clauses | E | semicolon for clauses 1 and 2, closing parenthesis for clause 3 |
| Another item in a parameter, argument, print, or initializer list | comma | that list's closing parenthesis, semicolon, or closing brace |
| Postfix suffix | opening parenthesis, opening bracket, increment, decrement | infix operators and expression boundaries |
| Infix continuation at a precedence level | operators at that level | weaker operators or an expression boundary |
| `else` branch | `else` | S, a closing brace, or `else` from an enclosing `if` |

Expression boundaries are semicolon, comma, closing parenthesis, closing bracket, and closing brace. The infix parser reduces a pending operator when it binds more tightly than the incoming operator, or equally tightly and left-associatively. This makes assignment and power group to the right. A parenthesis opens a group when an operand is expected and begins a call after an operand. Prefix `-` and infix `-` use that same distinction. No production reaches itself at its left edge without consuming a token.

There are two predictive overlaps to resolve. In a statement, `identifier ':'` selects a declaration and an identifier followed by any other token selects an expression. At file scope the token after `:` distinguishes `function` from `T`. For dangling `else`, the FIRST/FOLLOW overlap is resolved by consuming `else` in the innermost pending `if` that has completed its first body. The resulting choices match the EBNF, with that explicit rule for `else`.
