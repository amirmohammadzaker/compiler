#include "lexer.hpp"

#include <cstdlib>
#include <iostream>
#include <string_view>

namespace {

void check(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

} // namespace

int main() {
    using bminor::TokenKind;
    const bminor::Source source{"sample.bminor", "return returnValue\r\n\t<= < == = ++ +"};
    const auto tokens = bminor::lex(source);

    check(tokens.size() == 16, "unexpected token count");
    check(tokens[0].kind == TokenKind::KwReturn, "keyword classification");
    check(tokens[2].kind == TokenKind::Identifier && tokens[2].lexeme == "returnValue",
          "longer identifiers must not be split into keywords");
    check(tokens[4].kind == TokenKind::LessEqual && tokens[4].lexeme == "<=",
          "longest matching operator");
    check(tokens[4].location.file == source.file && tokens[4].location.line == 2 &&
          tokens[4].location.column == 2 && tokens[4].location.offset == 21,
          "file, offset, line and column after CRLF and tab");
    check(tokens[8].kind == TokenKind::Equal && tokens[10].kind == TokenKind::Assign &&
          tokens[12].kind == TokenKind::Increment && tokens[14].kind == TokenKind::Plus,
          "operator classification");
    check(tokens.back().kind == TokenKind::End &&
          tokens.back().location.offset == source.text.size(), "end-of-input position");

    const bminor::Source mixed{
        "literals.bminor",
        "true false falseValue 42 -5 'a' '\\n' \"\\\"\\0\" // remark\r\n/*x\ny*/name"
    };
    const auto mixed_tokens = bminor::lex(mixed);
    std::vector<bminor::Token> significant;
    for (const auto& token : mixed_tokens) {
        if (token.kind != TokenKind::Whitespace) {
            significant.push_back(token);
        }
    }
    const TokenKind expected[] = {
        TokenKind::BooleanLiteral, TokenKind::BooleanLiteral, TokenKind::Identifier,
        TokenKind::IntegerLiteral, TokenKind::Minus, TokenKind::IntegerLiteral,
        TokenKind::CharacterLiteral, TokenKind::CharacterLiteral, TokenKind::StringLiteral,
        TokenKind::LineComment, TokenKind::BlockComment, TokenKind::Identifier, TokenKind::End
    };
    check(significant.size() == sizeof(expected) / sizeof(expected[0]), "mixed token count");
    for (std::size_t index = 0; index < significant.size(); ++index) {
        check(significant[index].kind == expected[index], "mixed token kind");
    }
    check(significant[8].lexeme == "\"\\\"\\0\"", "raw string escape spellings");
    check(significant[9].lexeme == "// remark" && significant[10].lexeme == "/*x\ny*/",
          "exact comment boundaries");
    check(significant[11].location.line == 3 && significant[11].location.column == 4,
          "source location after multiline comment");

    std::string reconstructed;
    for (const auto& token : tokens) {
        reconstructed += token.lexeme;
    }
    check(reconstructed == source.text, "unmodified source bytes");
}
