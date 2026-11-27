#include "lexer.hpp"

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
    {"while", TokenKind::KwWhile}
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

    std::vector<Token> scan() {
        std::vector<Token> tokens;
        while (!at_end()) {
            const Location start = location();
            const TokenKind kind = scan_token();
            tokens.push_back({kind, start, text_.substr(start.offset, offset_ - start.offset)});
        }
        tokens.push_back({TokenKind::End, location(), {}});
        return tokens;
    }

private:
    std::string_view file_;
    std::string_view text_;
    std::size_t offset_ = 0;
    std::size_t line_ = 1;
    std::size_t column_ = 1;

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

    TokenKind scan_word() {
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
        return TokenKind::Identifier;
    }

    TokenKind scan_token() {
        if (word_start(peek())) {
            return scan_word();
        }
        if (whitespace(peek())) {
            do {
                advance();
            } while (whitespace(peek()));
            return TokenKind::Whitespace;
        }
        for (const auto& spelling : symbols) {
            if (text_.substr(offset_, spelling.text.size()) == spelling.text) {
                for (std::size_t index = 0; index < spelling.text.size(); ++index) {
                    advance();
                }
                return spelling.kind;
            }
        }

        advance();
        return TokenKind::Invalid;
    }
};

} // namespace

std::vector<Token> lex(const Source& source) {
    return Lexer(source).scan();
}

} // namespace bminor
