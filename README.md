# B-Minor source highlighter

This C++17 tool tokenizes B-Minor source, builds an abstract syntax tree, and highlights the original text as ANSI output or a self-contained HTML page. It distinguishes function names from variable names using the AST.

## Build and run

From the repository root, build with a C++17 compiler. For example, with GCC:

~~~sh
g++ -std=c++17 -Wall -Wextra -Wpedantic -Isrc src/lexer.cpp src/parser.cpp src/highlight.cpp src/main.cpp -o bminor
./bminor --ansi examples/arrays.bminor
./bminor --html examples/arrays.bminor > arrays.html
~~~

On Windows with MinGW, the same build command produces `bminor.exe`. Run it as `.\bminor.exe`. For byte-preserving redirection from a native command, use PowerShell 7.4 or later or Command Prompt.

Source paths support Unicode file and directory names on Windows. Diagnostic paths are written as UTF-8.

The highlighter writes source to standard output and diagnostics to standard error. It still renders malformed input and returns a nonzero exit status if analysis reports errors. ANSI output preserves the original source bytes when its styling sequences are removed. HTML escapes source text and embeds its stylesheet.

## Verification

Build and run the tests without defining `NDEBUG`.

~~~sh
g++ -std=c++17 -Wall -Wextra -Wpedantic -Isrc src/lexer.cpp tests/lexer_tests.cpp -o lexer_tests
g++ -std=c++17 -Wall -Wextra -Wpedantic -Isrc src/lexer.cpp src/parser.cpp tests/parser_tests.cpp -o parser_tests
g++ -std=c++17 -Wall -Wextra -Wpedantic -Isrc src/lexer.cpp src/parser.cpp src/highlight.cpp tests/highlight_tests.cpp -o highlight_tests
./lexer_tests
./parser_tests
./highlight_tests
~~~

The command-line regression test exercises Persian file names. Run `python tests/cli_tests.py ./bminor` or `python tests/cli_tests.py .\bminor.exe` on Windows.

See [the language reference](docs/phase1.md) for the lexical rules, grammar, and parser decisions. The tool checks lexical and syntactic structure for phase 1. Type checking and other semantic rules are part of the next phase.
