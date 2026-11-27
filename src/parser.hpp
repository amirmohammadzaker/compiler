#ifndef BMINOR_PARSER_HPP
#define BMINOR_PARSER_HPP

#include "ast.hpp"

namespace bminor {

struct ParseResult {
    Program program;
    std::vector<Diagnostic> diagnostics;
};

// Parse the token stream returned by lex, including its end-of-input token.
ParseResult parse(const LexResult& input);

} // namespace bminor

#endif
