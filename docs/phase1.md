# B-Minor phase 1 language reference

This is a local practice implementation of the compiler front end described in the course's phase 1 handout. The language reference is Appendix B of Douglas Thain's *Introduction to Compilers and Language Design*, second edition, printed pages 221–226. Chapter 6 describes the AST and the top-level declaration sequence.

## Lexical rules

| Category | Rule |
| --- | --- |
| Reserved words | `array boolean char else for function if integer print return string void while` |
| Boolean literals | `true` and `false` are reserved spellings emitted as literals. |
| Identifier | `[A-Za-z_][A-Za-z_0-9]*`, at most 256 characters. |
| Decimal integer | `[0-9]+`. The minus sign is a separate token and can form unary negation or subtraction. The language's value type is signed 64-bit. |
| Character | One ASCII character or one escape between single quotes. |
| String | Double quotes enclosing zero or more ASCII characters or escapes. The decoded content is limited to 256 characters. |
| Escape | Backslash followed by an ASCII character on the same line. `\n` represents a line feed, `\0` represents a null, and other escapes represent the following character. |
| Operators | `+ - * / % ^ ++ -- ! < <= > >= == != &&` plus logical OR (`\|\|`) and assignment (`=`). |
| Delimiters | `(`, `)`, `[`, `]`, `{`, `}`, `,`, `:`, `;`. |
| Whitespace | Space, tab, LF, and CR. CRLF advances one line. A tab advances one source column. |
| Comments | `//` through the end of the line. `/*` through the first `*/`. |

Select the longest matching lexeme and then classify a complete identifier-shaped lexeme as reserved, boolean, or an identifier. Preserve the original bytes and the starting file, line, and column for each token. Whitespace and comments stay available for presentation and are skipped by the parser. Treat unmatched characters, malformed literals, and unterminated block comments as lexical errors. Report their starting position and advance through the erroneous input.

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

- Use recursive descent. After `identifier ':'`, the next token distinguishes a function from a variable declaration. In a statement, looking ahead from an identifier to `:` distinguishes a local declaration from an expression. Expression levels consume operators iteratively for left associativity and recurse on the right for assignment and exponentiation. The grammar avoids left recursion.
- Attach `else` to the nearest unmatched `if`. Keep `while` reserved because Appendix B.2 lists it and provide no `while` statement production because Appendix B.5 excludes that statement.
- Appendix B.4 places logical operators in one row and comparisons in one row while referring to C precedence. This implementation follows C's ordering within those rows: `&&` binds above `||` and relational comparisons above equality. The book places prefix negation and logical not above exponentiation. Right-associative exponentiation is a design choice for this implementation.
- For syntax analysis, accept expression-valued array sizes, optional `for` clauses, and a bare `return`. Defer value range, constant initializers, argument and return types, assignability, and the entry-point requirement to semantic analysis. The parser can consequently handle source fragments for highlighting.
- Recover from syntax errors by advancing to a statement terminator, closing brace, or viable following declaration or statement. Retain source positions and the AST nodes that were parsed successfully.
