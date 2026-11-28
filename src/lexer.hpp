#ifndef BMINOR_LEXER_HPP
#define BMINOR_LEXER_HPP

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace bminor {

enum class TokenKind {
    End, Invalid, Whitespace, LineComment, BlockComment, Identifier,
    IntegerLiteral, BooleanLiteral, CharacterLiteral, StringLiteral,
    KwArray, KwBoolean, KwChar, KwElse, KwFor, KwFunction, KwIf,
    KwInteger, KwPrint, KwReturn, KwString, KwVoid, KwWhile,
    Plus, Minus, Star, Slash, Percent, Caret, Increment, Decrement, Bang,
    Less, LessEqual, Greater, GreaterEqual, Equal, NotEqual, And, Or, Assign,
    LeftParen, RightParen, LeftBracket, RightBracket, LeftBrace, RightBrace,
    Comma, Colon, Semicolon
};

struct Source {
    std::string file;
    std::string text;
};

struct Location {
    std::string_view file;
    std::size_t offset;
    std::size_t line;
    std::size_t column;
};

struct Token {
    TokenKind kind;
    Location location;
    std::string_view lexeme;
};

enum class DiagnosticStage { Lexer, Parser };

struct Diagnostic {
    DiagnosticStage stage;
    Location location;
    std::string message;
    // Missing delimiters use a location without styling the following token.
    bool points_to_token = true;
};

struct LexResult {
    std::vector<Token> tokens;
    std::vector<Diagnostic> diagnostics;
};

// Source owns the text and file name referenced by the result.
LexResult lex(const Source& source);

} // namespace bminor

#endif
