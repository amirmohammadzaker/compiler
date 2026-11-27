#include "parser.hpp"

#include <algorithm>
#include <initializer_list>
#include <utility>

namespace bminor {
namespace {

struct ParseError {
    Diagnostic diagnostic;
    bool already_reported;
};

class Nesting {
public:
    explicit Nesting(std::size_t& level) : level_(level) { ++level_; }
    ~Nesting() { --level_; }

    Nesting(const Nesting&) = delete;
    Nesting& operator=(const Nesting&) = delete;

private:
    std::size_t& level_;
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
        while (!at(TokenKind::End)) {
            const auto start = position_;
            try {
                program.declarations.push_back(declaration());
            } catch (ParseError& error) {
                recover(std::move(error), start, false);
            }
        }
        program.expression_storage = std::move(expressions_);
        return {std::move(program), std::move(diagnostics_)};
    }

private:
    std::vector<Token> tokens_;
    std::vector<std::unique_ptr<Expr>> expressions_;

    Expr* make_expr(ExprKind kind, Location start, const Token& token) {
        expressions_.push_back(std::make_unique<Expr>(kind, start, token));
        return expressions_.back().get();
    }
    std::size_t position_ = 0;
    std::size_t depth_ = 0;
    std::vector<Diagnostic> diagnostics_;

    Nesting descend() {
        constexpr std::size_t max_depth = 512;
        if (depth_ >= max_depth) {
            fail("syntax nesting is too deep");
        }
        return Nesting(depth_);
    }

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
        throw ParseError{{DiagnosticStage::Parser, current().location, std::move(message)},
                         at(TokenKind::Invalid)};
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
        const auto nesting = descend();
        if (!at(TokenKind::KwArray)) {
            return atomic_type(false);
        }
        auto type = std::make_unique<Type>(advance());
        expect(TokenKind::LeftBracket, "expected '[' after 'array'");
        if (!allows_unsized || !at(TokenKind::RightBracket)) {
            type->size = expression();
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
        if (match(TokenKind::Assign)) {
            result->kind = DeclKind::FunctionDefinition;
            result->body = block();
        } else {
            expect(TokenKind::Semicolon, "expected ';' after function prototype");
        }
        return result;
    }

    Expr* expression() {
        return assignment();
    }

    Expr* assignment() {
        const auto nesting = descend();
        auto left = logical_or();
        if (at(TokenKind::Assign)) {
            const auto op = advance();
            auto right = assignment();
            return binary(left, op, right);
        }
        return left;
    }

    using ExprRule = Expr* (Parser::*)();

    Expr* binary(Expr* left, const Token& op,
                                 Expr* right) {
        auto node = make_expr(ExprKind::Binary, left->location, op);
        node->children.push_back(left);
        node->children.push_back(right);
        return node;
    }

    Expr* left_associative(ExprRule operand,
                                           std::initializer_list<TokenKind> operators) {
        auto left = (this->*operand)();
        while (std::find(operators.begin(), operators.end(), current().kind) != operators.end()) {
            const auto op = advance();
            auto right = (this->*operand)();
            left = binary(left, op, right);
        }
        return left;
    }

    Expr* logical_or() {
        return left_associative(&Parser::logical_and, {TokenKind::Or});
    }

    Expr* logical_and() {
        return left_associative(&Parser::equality, {TokenKind::And});
    }

    Expr* equality() {
        return left_associative(&Parser::comparison, {TokenKind::Equal, TokenKind::NotEqual});
    }

    Expr* comparison() {
        return left_associative(&Parser::addition,
                                {TokenKind::Less, TokenKind::LessEqual, TokenKind::Greater,
                                 TokenKind::GreaterEqual});
    }

    Expr* addition() {
        return left_associative(&Parser::multiplication, {TokenKind::Plus, TokenKind::Minus});
    }

    Expr* multiplication() {
        return left_associative(&Parser::power,
                                {TokenKind::Star, TokenKind::Slash, TokenKind::Percent});
    }

    Expr* power() {
        const auto nesting = descend();
        auto left = prefix();
        if (at(TokenKind::Caret)) {
            const auto op = advance();
            auto right = power();
            return binary(left, op, right);
        }
        return left;
    }

    Expr* prefix() {
        const auto nesting = descend();
        if (at(TokenKind::Minus) || at(TokenKind::Bang)) {
            const auto op = advance();
            auto node = make_expr(ExprKind::Prefix, op.location, op);
            node->children.push_back(prefix());
            return node;
        }
        return postfix();
    }

    void append_expression_list(std::vector<Expr*>& values) {
        do {
            values.push_back(expression());
        } while (match(TokenKind::Comma));
    }

    Expr* postfix() {
        auto base = primary();
        while (true) {
            if (at(TokenKind::LeftParen)) {
                const auto opener = advance();
                auto call = make_expr(ExprKind::Call, base->location, opener);
                call->children.push_back(base);
                if (!at(TokenKind::RightParen)) {
                    append_expression_list(call->children);
                }
                expect(TokenKind::RightParen, "expected ')' after arguments");
                base = call;
            } else if (at(TokenKind::LeftBracket)) {
                const auto opener = advance();
                auto index = make_expr(ExprKind::Index, base->location, opener);
                index->children.push_back(base);
                index->children.push_back(expression());
                expect(TokenKind::RightBracket, "expected ']' after index");
                base = index;
            } else if (at(TokenKind::Increment) || at(TokenKind::Decrement)) {
                const auto op = advance();
                auto update = make_expr(ExprKind::Postfix, base->location, op);
                update->children.push_back(base);
                base = update;
            } else {
                return base;
            }
        }
    }

    Expr* primary() {
        const auto token = current();
        switch (token.kind) {
        case TokenKind::Identifier:
            advance();
            return make_expr(ExprKind::Name, token.location, token);
        case TokenKind::IntegerLiteral:
        case TokenKind::BooleanLiteral:
        case TokenKind::CharacterLiteral:
        case TokenKind::StringLiteral:
            advance();
            return make_expr(ExprKind::Literal, token.location, token);
        case TokenKind::LeftParen: {
            advance();
            auto node = make_expr(ExprKind::Parenthesized, token.location, token);
            node->children.push_back(expression());
            expect(TokenKind::RightParen, "expected ')' after expression");
            return node;
        }
        default:
            fail("expected an expression");
        }
    }

    std::unique_ptr<Decl> declaration(bool allows_function = true) {
        const auto name = expect(TokenKind::Identifier, "expected declaration name");
        expect(TokenKind::Colon, "expected ':' after declaration name");
        if (allows_function && match(TokenKind::KwFunction)) {
            return function_declaration(name);
        }
        auto result = std::make_unique<Decl>(DeclKind::Variable, name);
        result->type = variable_type(false);
        if (match(TokenKind::Assign)) {
            result->initializer = initializer();
        }
        expect(TokenKind::Semicolon, "expected ';' after variable declaration");
        return result;
    }

    Expr* initializer() {
        const auto nesting = descend();
        if (!at(TokenKind::LeftBrace)) {
            return expression();
        }
        const auto open = advance();
        auto list = make_expr(ExprKind::Initializer, open.location, open);
        do {
            list->children.push_back(initializer());
        } while (match(TokenKind::Comma));
        expect(TokenKind::RightBrace, "expected '}' after initializer list");
        return list;
    }

    bool begins_declaration() const {
        return at(TokenKind::Identifier) && tokens_[position_ + 1].kind == TokenKind::Colon;
    }

    bool begins_statement() const {
        return begins_declaration() || at(TokenKind::LeftBrace) || at(TokenKind::KwIf) ||
               at(TokenKind::KwFor) || at(TokenKind::KwReturn) || at(TokenKind::KwPrint);
    }

    void recover(ParseError error, std::size_t start, bool in_block) {
        if (!error.already_reported) {
            diagnostics_.push_back(std::move(error.diagnostic));
        }

        // Skip over braces belonging to the rejected construct, not the block
        // that owns this loop.
        std::size_t braces = 0;
        const auto count_brace = [&braces](TokenKind kind) {
            if (kind == TokenKind::LeftBrace) {
                ++braces;
            } else if (kind == TokenKind::RightBrace && braces > 0) {
                --braces;
            }
        };
        for (auto index = start; index < position_; ++index) {
            count_brace(tokens_[index].kind);
        }
        while (!at(TokenKind::End)) {
            if (braces == 0) {
                if (match(TokenKind::Semicolon)) {
                    return;
                }
                if (in_block && at(TokenKind::RightBrace)) {
                    return;
                }
                if (position_ > start && (in_block ? begins_statement() : begins_declaration())) {
                    return;
                }
            }
            count_brace(advance().kind);
        }
    }

    std::unique_ptr<Stmt> block() {
        const auto open = expect(TokenKind::LeftBrace, "expected '{' to start block");
        auto result = std::make_unique<Stmt>(StmtKind::Block, open.location);
        while (!at(TokenKind::RightBrace) && !at(TokenKind::End)) {
            const auto start = position_;
            try {
                result->statements.push_back(statement());
            } catch (ParseError& error) {
                recover(std::move(error), start, true);
            }
        }
        if (!match(TokenKind::RightBrace)) {
            diagnostics_.push_back({DiagnosticStage::Parser, current().location,
                                    "expected '}' to close block"});
        }
        return result;
    }

    std::unique_ptr<Stmt> if_statement(const Token& keyword) {
        auto result = std::make_unique<Stmt>(StmtKind::If, keyword.location);
        expect(TokenKind::LeftParen, "expected '(' after 'if'");
        result->expressions.push_back(expression());
        expect(TokenKind::RightParen, "expected ')' after condition");
        result->statements.push_back(statement());
        if (match(TokenKind::KwElse)) {
            result->statements.push_back(statement());
        }
        return result;
    }

    std::unique_ptr<Stmt> for_statement(const Token& keyword) {
        auto result = std::make_unique<Stmt>(StmtKind::For, keyword.location);
        expect(TokenKind::LeftParen, "expected '(' after 'for'");
        for (int clause = 0; clause < 2; ++clause) {
            result->expressions.push_back(at(TokenKind::Semicolon) ? nullptr : expression());
            expect(TokenKind::Semicolon, "expected ';' after for clause");
        }
        result->expressions.push_back(at(TokenKind::RightParen) ? nullptr : expression());
        expect(TokenKind::RightParen, "expected ')' after for clauses");
        result->statements.push_back(statement());
        return result;
    }

    std::unique_ptr<Stmt> statement() {
        const auto nesting = descend();
        const auto start = current();
        if (at(TokenKind::LeftBrace)) {
            return block();
        }
        if (begins_declaration()) {
            auto result = std::make_unique<Stmt>(StmtKind::Declaration, start.location);
            result->declaration = declaration(false);
            return result;
        }
        if (match(TokenKind::KwIf)) {
            return if_statement(start);
        }
        if (match(TokenKind::KwFor)) {
            return for_statement(start);
        }
        if (match(TokenKind::KwPrint)) {
            auto result = std::make_unique<Stmt>(StmtKind::Print, start.location);
            append_expression_list(result->expressions);
            expect(TokenKind::Semicolon, "expected ';' after print");
            return result;
        }
        if (match(TokenKind::KwReturn)) {
            auto result = std::make_unique<Stmt>(StmtKind::Return, start.location);
            if (!at(TokenKind::Semicolon)) {
                result->expressions.push_back(expression());
            }
            expect(TokenKind::Semicolon, "expected ';' after return");
            return result;
        }
        auto result = std::make_unique<Stmt>(StmtKind::Expression, start.location);
        result->expressions.push_back(expression());
        expect(TokenKind::Semicolon, "expected ';' after expression");
        return result;
    }
};

} // namespace

ParseResult parse(const LexResult& input) {
    return Parser(input.tokens).run();
}

} // namespace bminor
