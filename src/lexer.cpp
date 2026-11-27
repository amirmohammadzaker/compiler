#include "lexer.hpp"

#include <utility>

namespace bminor {
namespace {

struct Spelling {
    std::string_view text;
    TokenKind kind;
};

constexpr Spelling words[] = {
    {"array", TokenKind::KwArray}, {"boolean", TokenKind::KwBoolean},
    {"char", TokenKind::KwChar}, {"else", TokenKind::KwElse},
    {"for", TokenKind::KwFor}, {"function", TokenKind::KwFunction},
    {"if", TokenKind::KwIf}, {"integer", TokenKind::KwInteger},
    {"print", TokenKind::KwPrint}, {"return", TokenKind::KwReturn},
    {"string", TokenKind::KwString}, {"void", TokenKind::KwVoid},
    {"while", TokenKind::KwWhile}, {"true", TokenKind::BooleanLiteral},
    {"false", TokenKind::BooleanLiteral}
};

// Longer spellings take priority over their one-character prefixes.
constexpr Spelling symbols[] = {
    {"++", TokenKind::Increment}, {"--", TokenKind::Decrement},
    {"<=", TokenKind::LessEqual}, {">=", TokenKind::GreaterEqual},
    {"==", TokenKind::Equal}, {"!=", TokenKind::NotEqual},
    {"&&", TokenKind::And}, {"||", TokenKind::Or},
    {"+", TokenKind::Plus}, {"-", TokenKind::Minus}, {"*", TokenKind::Star},
    {"/", TokenKind::Slash}, {"%", TokenKind::Percent}, {"^", TokenKind::Caret},
    {"!", TokenKind::Bang}, {"<", TokenKind::Less}, {">", TokenKind::Greater},
    {"=", TokenKind::Assign}, {"(", TokenKind::LeftParen},
    {")", TokenKind::RightParen}, {"[", TokenKind::LeftBracket},
    {"]", TokenKind::RightBracket}, {"{", TokenKind::LeftBrace},
    {"}", TokenKind::RightBrace}, {",", TokenKind::Comma},
    {":", TokenKind::Colon}, {";", TokenKind::Semicolon}
};

bool digit(char value) {
    return value >= '0' && value <= '9';
}

bool word_start(char value) {
    return value == '_' ||
           (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z');
}

bool whitespace(char value) {
    return value == ' ' || value == '\t' || value == '\r' || value == '\n';
}

class Lexer {
public:
    explicit Lexer(const Source& source) : file_(source.file), text_(source.text) {}

    LexResult scan() {
        std::vector<Token> tokens;
        while (!at_end()) {
            const Location start = location();
            const TokenKind kind = scan_token(start);
            tokens.push_back({kind, start, text_.substr(start.offset, offset_ - start.offset)});
        }
        tokens.push_back({TokenKind::End, location(), {}});
        return {std::move(tokens), std::move(diagnostics_)};
    }

private:
    std::string_view file_;
    std::string_view text_;
    std::size_t offset_ = 0;
    std::size_t line_ = 1;
    std::size_t column_ = 1;
    std::vector<Diagnostic> diagnostics_;

    TokenKind invalid(Location start, const char* message) {
        diagnostics_.push_back({DiagnosticStage::Lexer, start, message});
        return TokenKind::Invalid;
    }

    bool at_end() const {
        return offset_ == text_.size();
    }

    Location location() const {
        return {file_, offset_, line_, column_};
    }

    char peek() const {
        return at_end() ? '\0' : text_[offset_];
    }

    void advance() {
        const char value = text_[offset_++];
        if (value == '\r') {
            ++line_;
            column_ = 1;
        } else if (value == '\n') {
            if (offset_ < 2 || text_[offset_ - 2] != '\r') {
                ++line_;
            }
            column_ = 1;
        } else {
            ++column_;
        }
    }

    TokenKind scan_word(Location location) {
        const auto start = offset_;
        do {
            advance();
        } while (word_start(peek()) || digit(peek()));

        const auto word = text_.substr(start, offset_ - start);
        for (const auto& spelling : words) {
            if (word == spelling.text) {
                return spelling.kind;
            }
        }
        if (word.size() > 256) {
            return invalid(location, "identifier exceeds 256 characters");
        }
        return TokenKind::Identifier;
    }

    bool matches(std::string_view spelling) const {
        return text_.substr(offset_, spelling.size()) == spelling;
    }

    void advance(std::size_t count) {
        for (std::size_t index = 0; index < count; ++index) {
            advance();
        }
    }

    bool at_line_end() const {
        return peek() == '\r' || peek() == '\n';
    }

    TokenKind scan_line_comment() {
        advance(2);
        while (!at_end() && !at_line_end()) {
            advance();
        }
        return TokenKind::LineComment;
    }

    TokenKind scan_block_comment(Location start) {
        advance(2);
        while (!at_end() && !matches("*/")) {
            advance();
        }
        if (at_end()) {
            return invalid(start, "unterminated block comment");
        }
        advance(2);
        return TokenKind::BlockComment;
    }

    TokenKind scan_quoted(Location start) {
        const char quote = peek();
        advance();

        std::size_t characters = 0;
        bool ascii = true;
        while (!at_end() && !at_line_end() && peek() != quote) {
            if (peek() == '\\') {
                advance();
                if (at_end() || at_line_end()) {
                    break;
                }
            }
            ascii = ascii && static_cast<unsigned char>(peek()) > 0 &&
                    static_cast<unsigned char>(peek()) <= 127;
            ++characters;
            advance();
        }
        if (peek() != quote) {
            return invalid(start, quote == '\'' ? "unterminated character literal"
                                               : "unterminated string literal");
        }
        advance();

        if (!ascii) {
            return invalid(start, "literal contains a non-ASCII or unescaped null byte");
        }
        if (quote == '\'' && characters != 1) {
            return invalid(start, "character literal must contain exactly one character");
        }
        if (characters > 256) {
            return invalid(start, "string literal exceeds 256 characters");
        }
        return quote == '\'' ? TokenKind::CharacterLiteral : TokenKind::StringLiteral;
    }

    TokenKind scan_token(Location start) {
        if (word_start(peek())) {
            return scan_word(start);
        }
        if (digit(peek())) {
            do {
                advance();
            } while (digit(peek()));
            return TokenKind::IntegerLiteral;
        }
        if (peek() == '"' || peek() == '\'') {
            return scan_quoted(start);
        }
        if (matches("//")) {
            return scan_line_comment();
        }
        if (matches("/*")) {
            return scan_block_comment(start);
        }
        if (whitespace(peek())) {
            do {
                advance();
            } while (whitespace(peek()));
            return TokenKind::Whitespace;
        }
        for (const auto& spelling : symbols) {
            if (matches(spelling.text)) {
                advance(spelling.text.size());
                return spelling.kind;
            }
        }

        advance();
        return invalid(start, "unrecognized character");
    }
};

} // namespace

LexResult lex(const Source& source) {
    return Lexer(source).scan();
}

} // namespace bminor
