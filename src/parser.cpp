#include "parser.hpp"

#include <utility>

namespace bminor {
namespace {

struct ParseError {
    Diagnostic diagnostic;
};

bool is_trivia(TokenKind kind) {
    return kind == TokenKind::Whitespace || kind == TokenKind::LineComment ||
           kind == TokenKind::BlockComment;
}

bool is_atomic_type(TokenKind kind) {
    return kind == TokenKind::KwInteger || kind == TokenKind::KwBoolean ||
           kind == TokenKind::KwChar || kind == TokenKind::KwString;
}

class Parser {
public:
    explicit Parser(const std::vector<Token>& input) {
        tokens_.reserve(input.size());
        for (const auto& token : input) {
            if (!is_trivia(token.kind)) {
                tokens_.push_back(token);
            }
        }
    }

    ParseResult run() {
        Program program(current().location);
        std::vector<Diagnostic> diagnostics;
        try {
            while (!at(TokenKind::End)) {
                program.declarations.push_back(declaration());
            }
        } catch (ParseError& error) {
            diagnostics.push_back(std::move(error.diagnostic));
        }
        program.expression_storage = std::move(expressions_);
        return {std::move(program), std::move(diagnostics)};
    }

private:
    std::vector<Token> tokens_;
    std::vector<std::unique_ptr<Expr>> expressions_;

    Expr* make_expr(ExprKind kind, Location start, const Token& token) {
        expressions_.push_back(std::make_unique<Expr>(kind, start, token));
        return expressions_.back().get();
    }
    std::size_t position_ = 0;

    const Token& current() const {
        return tokens_[position_];
    }

    bool at(TokenKind kind) const {
        return current().kind == kind;
    }

    Token advance() {
        const Token token = current();
        if (!at(TokenKind::End)) {
            ++position_;
        }
        return token;
    }

    bool match(TokenKind kind) {
        if (!at(kind)) {
            return false;
        }
        advance();
        return true;
    }

    [[noreturn]] void fail(std::string message) const {
        throw ParseError{{DiagnosticStage::Parser, current().location, std::move(message)}};
    }

    Token expect(TokenKind kind, const char* message) {
        if (!at(kind)) {
            fail(message);
        }
        return advance();
    }

    std::unique_ptr<Type> atomic_type(bool allows_void) {
        if (!is_atomic_type(current().kind) && !(allows_void && at(TokenKind::KwVoid))) {
            fail(allows_void ? "expected a return type" : "expected a variable type");
        }
        return std::make_unique<Type>(advance());
    }

    std::unique_ptr<Type> variable_type(bool allows_unsized) {
        if (!at(TokenKind::KwArray)) {
            return atomic_type(false);
        }
        auto type = std::make_unique<Type>(advance());
        expect(TokenKind::LeftBracket, "expected '[' after 'array'");
        if (!allows_unsized || !at(TokenKind::RightBracket)) {
            const auto size = expect(TokenKind::IntegerLiteral, "expected an array size");
            type->size = make_expr(ExprKind::Literal, size.location, size);
        }
        expect(TokenKind::RightBracket, "expected ']' after array size");
        type->element = variable_type(allows_unsized);
        return type;
    }

    Parameter parameter() {
        Parameter result(expect(TokenKind::Identifier, "expected parameter name"));
        expect(TokenKind::Colon, "expected ':' after parameter name");
        result.type = variable_type(true);
        return result;
    }

    std::unique_ptr<Decl> function_declaration(const Token& name) {
        auto result = std::make_unique<Decl>(DeclKind::FunctionPrototype, name);
        result->type = atomic_type(true);
        expect(TokenKind::LeftParen, "expected '(' before the parameter list");
        if (!at(TokenKind::RightParen)) {
            do {
                result->parameters.push_back(parameter());
            } while (match(TokenKind::Comma));
        }
        expect(TokenKind::RightParen, "expected ')' after the parameter list");
        expect(TokenKind::Semicolon, "expected ';' after function prototype");
        return result;
    }

    std::unique_ptr<Decl> declaration() {
        const auto name = expect(TokenKind::Identifier, "expected declaration name");
        expect(TokenKind::Colon, "expected ':' after declaration name");
        if (match(TokenKind::KwFunction)) {
            return function_declaration(name);
        }
        auto result = std::make_unique<Decl>(DeclKind::Variable, name);
        result->type = variable_type(false);
        expect(TokenKind::Semicolon, "expected ';' after variable declaration");
        return result;
    }
};

} // namespace

ParseResult parse(const LexResult& input) {
    return Parser(input.tokens).run();
}

} // namespace bminor
