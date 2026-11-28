#include "parser.hpp"

#include <algorithm>
#include <utility>

namespace bminor {
namespace {

struct ParseError {
    Diagnostic diagnostic;
    bool already_reported;
};

bool is_trivia(TokenKind kind) {
    return kind == TokenKind::Whitespace || kind == TokenKind::LineComment ||
           kind == TokenKind::BlockComment;
}

bool is_atomic_type(TokenKind kind) {
    return kind == TokenKind::KwInteger || kind == TokenKind::KwBoolean ||
           kind == TokenKind::KwChar || kind == TokenKind::KwString;
}

bool is_literal(TokenKind kind) {
    return kind == TokenKind::IntegerLiteral || kind == TokenKind::BooleanLiteral ||
           kind == TokenKind::CharacterLiteral || kind == TokenKind::StringLiteral;
}

bool begins_expression(TokenKind kind) {
    return is_literal(kind) || kind == TokenKind::Identifier ||
           kind == TokenKind::LeftParen || kind == TokenKind::Minus || kind == TokenKind::Bang;
}

struct BinaryOperator {
    int precedence;
    bool right_associative = false;
};

BinaryOperator binary_operator(TokenKind kind) {
    switch (kind) {
    case TokenKind::Assign:       return {1, true};
    case TokenKind::Or:           return {2};
    case TokenKind::And:          return {3};
    case TokenKind::Equal:
    case TokenKind::NotEqual:     return {4};
    case TokenKind::Less:
    case TokenKind::LessEqual:
    case TokenKind::Greater:
    case TokenKind::GreaterEqual: return {5};
    case TokenKind::Plus:
    case TokenKind::Minus:        return {6};
    case TokenKind::Star:
    case TokenKind::Slash:
    case TokenKind::Percent:      return {7};
    case TokenKind::Caret:        return {8, true};
    default:                      return {0};
    }
}

struct PendingOperator {
    Token token;
    int precedence;
    bool prefix = false;
};

struct ExpressionFrame {
    Expr* enclosure;
    // Operators below this index belong to the outer expression.
    std::size_t operator_base;
    bool needs_operand = true;
};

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
        program.type_storage = std::move(types_);
        program.statement_storage = std::move(statements_);
        return {std::move(program), std::move(diagnostics_)};
    }

private:
    std::vector<Token> tokens_;
    std::vector<std::unique_ptr<Expr>> expressions_;
    std::vector<std::unique_ptr<Type>> types_;
    std::vector<std::unique_ptr<Stmt>> statements_;
    std::size_t position_ = 0;
    std::vector<Diagnostic> diagnostics_;

    Expr* make_expr(ExprKind kind, Location start, const Token& token) {
        expressions_.push_back(std::make_unique<Expr>(kind, start, token));
        return expressions_.back().get();
    }

    Type* make_type(const Token& keyword) {
        types_.push_back(std::make_unique<Type>(keyword));
        return types_.back().get();
    }

    Stmt* make_stmt(StmtKind kind, Location start) {
        statements_.push_back(std::make_unique<Stmt>(kind, start));
        return statements_.back().get();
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

    Type* atomic_type(bool allows_void) {
        if (!is_atomic_type(current().kind) && !(allows_void && at(TokenKind::KwVoid))) {
            fail(allows_void ? "expected a return type" : "expected a variable type");
        }
        return make_type(advance());
    }

    Type* variable_type(bool allows_unsized) {
        Type* root = nullptr;
        Type** next = &root;
        while (at(TokenKind::KwArray)) {
            auto* type = make_type(advance());
            expect(TokenKind::LeftBracket, "expected '[' after 'array'");
            if (!allows_unsized || !at(TokenKind::RightBracket)) {
                type->size = expression();
            }
            expect(TokenKind::RightBracket, "expected ']' after array size");
            *next = type;
            next = &type->element;
        }
        *next = atomic_type(false);
        return root;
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

    void reduce(std::vector<PendingOperator>& operators, std::vector<Expr*>& operands) {
        const auto op = operators.back();
        operators.pop_back();
        auto* right = operands.back();
        operands.pop_back();
        if (op.prefix) {
            auto* node = make_expr(ExprKind::Prefix, op.token.location, op.token);
            node->children.push_back(right);
            operands.push_back(node);
        } else {
            auto* left = operands.back();
            auto* node = make_expr(ExprKind::Binary, left->location, op.token);
            node->children = {left, right};
            operands.back() = node;
        }
    }

    Expr* expression() {
        std::vector<Expr*> operands;
        std::vector<PendingOperator> operators;
        std::vector<ExpressionFrame> frames{{nullptr, 0}};
        while (true) {
            auto& frame = frames.back();
            auto* enclosure = frame.enclosure;
            const auto kind = current().kind;
            const bool empty_call = frame.needs_operand && enclosure &&
                enclosure->kind == ExprKind::Call && enclosure->children.size() == 1 &&
                at(TokenKind::RightParen) && operators.size() == frame.operator_base;

            if (frame.needs_operand && !empty_call) {
                if (kind == TokenKind::Minus || kind == TokenKind::Bang) {
                    constexpr int prefix_precedence = 9;
                    operators.push_back({advance(), prefix_precedence, true});
                } else if (kind == TokenKind::LeftParen) {
                    const auto opener = advance();
                    auto* group = make_expr(ExprKind::Parenthesized, opener.location, opener);
                    frames.push_back({group, operators.size()});
                } else {
                    if (kind != TokenKind::Identifier && !is_literal(kind)) {
                        fail("expected an expression");
                    }
                    const auto token = advance();
                    const auto node_kind =
                        kind == TokenKind::Identifier ? ExprKind::Name : ExprKind::Literal;
                    operands.push_back(make_expr(node_kind, token.location, token));
                    frame.needs_operand = false;
                }
                continue;
            }

            if (!empty_call) {
                // A postfix operator binds before any pending prefix or infix operator.
                if (kind == TokenKind::LeftParen || kind == TokenKind::LeftBracket) {
                    const auto opener = advance();
                    auto* base = operands.back();
                    operands.pop_back();
                    const auto node_kind =
                        kind == TokenKind::LeftParen ? ExprKind::Call : ExprKind::Index;
                    auto* postfix = make_expr(node_kind, base->location, opener);
                    postfix->children.push_back(base);
                    frames.push_back({postfix, operators.size()});
                    continue;
                }
                if (kind == TokenKind::Increment || kind == TokenKind::Decrement) {
                    const auto op = advance();
                    auto* base = operands.back();
                    auto* postfix = make_expr(ExprKind::Postfix, base->location, op);
                    postfix->children.push_back(base);
                    operands.back() = postfix;
                    continue;
                }
                const auto infix = binary_operator(kind);
                if (infix.precedence != 0) {
                    while (operators.size() > frame.operator_base &&
                           (operators.back().precedence > infix.precedence ||
                            (operators.back().precedence == infix.precedence && !infix.right_associative))) {
                        reduce(operators, operands);
                    }
                    operators.push_back({advance(), infix.precedence});
                    frame.needs_operand = true;
                    continue;
                }

                while (operators.size() > frame.operator_base) {
                    reduce(operators, operands);
                }
                if (!enclosure) {
                    return operands.back();
                }
                enclosure->children.push_back(operands.back());
                operands.pop_back();
            }

            if (enclosure->kind == ExprKind::Call && match(TokenKind::Comma)) {
                frame.needs_operand = true;
                continue;
            }
            if (enclosure->kind == ExprKind::Index) {
                expect(TokenKind::RightBracket, "expected ']' after index");
            } else if (enclosure->kind == ExprKind::Call) {
                expect(TokenKind::RightParen, "expected ')' after arguments");
            } else {
                expect(TokenKind::RightParen, "expected ')' after expression");
            }
            frames.pop_back();
            operands.push_back(enclosure);
            frames.back().needs_operand = false;
        }
    }

    void append_expression_list(std::vector<Expr*>& values) {
        do {
            values.push_back(expression());
        } while (match(TokenKind::Comma));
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
        const char* message = "expected ';' after variable declaration";
        if (allows_function) {
            expect(TokenKind::Semicolon, message);
        } else {
            finish_statement(message);
        }
        return result;
    }

    Expr* open_initializer() {
        const auto open = advance();
        return make_expr(ExprKind::Initializer, open.location, open);
    }

    Expr* initializer() {
        if (!at(TokenKind::LeftBrace)) {
            return expression();
        }
        auto* root = open_initializer();
        std::vector<Expr*> lists{root};
        while (true) {
            if (at(TokenKind::LeftBrace)) {
                auto* nested = open_initializer();
                lists.back()->children.push_back(nested);
                lists.push_back(nested);
                continue;
            }
            lists.back()->children.push_back(expression());
            while (!match(TokenKind::Comma)) {
                expect(TokenKind::RightBrace, "expected '}' after initializer list");
                lists.pop_back();
                if (lists.empty()) {
                    return root;
                }
            }
        }
    }

    bool begins_declaration() const {
        return at(TokenKind::Identifier) && tokens_[position_ + 1].kind == TokenKind::Colon;
    }

    bool begins_function() const {
        return begins_declaration() && tokens_[position_ + 2].kind == TokenKind::KwFunction;
    }

    bool begins_statement() const {
        return begins_declaration() || at(TokenKind::LeftBrace) || at(TokenKind::KwIf) ||
               at(TokenKind::KwFor) || at(TokenKind::KwReturn) || at(TokenKind::KwPrint);
    }

    void report_missing(const char* message) {
        diagnostics_.push_back({DiagnosticStage::Parser, current().location, message, false});
    }

    void finish_statement(const char* message) {
        if (match(TokenKind::Semicolon)) {
            return;
        }
        const bool starts_on_new_line = current().location.line > tokens_[position_ - 1].location.line;
        if (at(TokenKind::End) || at(TokenKind::RightBrace) || at(TokenKind::KwElse) ||
            begins_statement() || (starts_on_new_line && begins_expression(current().kind))) {
            report_missing(message);
            return;
        }
        fail(message);
    }

    void recover(ParseError error, std::size_t start, bool in_block) {
        if (!error.already_reported) {
            diagnostics_.push_back(std::move(error.diagnostic));
        }

        // Ignore brace boundaries within the abandoned construct.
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
                if (in_block && (at(TokenKind::RightBrace) || begins_function())) {
                    return;
                }
                if (position_ > start && (in_block ? begins_statement() || at(TokenKind::KwElse)
                                                   : begins_declaration())) {
                    return;
                }
            }
            count_brace(advance().kind);
        }
    }

    Stmt* open_block() {
        const auto open = expect(TokenKind::LeftBrace, "expected '{' to start block");
        return make_stmt(StmtKind::Block, open.location);
    }

    Stmt* block() {
        auto* root = open_block();
        std::vector<Stmt*> pending{root};
        const auto complete = [&pending] {
            auto* finished = pending.back();
            pending.pop_back();
            if (!pending.empty()) {
                pending.back()->statements.push_back(finished);
            }
        };

        while (!pending.empty()) {
            auto* parent = pending.back();
            if (parent->kind == StmtKind::Block) {
                if (match(TokenKind::RightBrace)) {
                    complete();
                    continue;
                }
                if (at(TokenKind::End) || begins_function()) {
                    report_missing("expected '}' to close block");
                    complete();
                    continue;
                }
                if (at(TokenKind::KwElse)) {
                    const auto enclosing_if = std::find_if(
                        pending.rbegin(), pending.rend(), [](const Stmt* statement) {
                            return statement->kind == StmtKind::If && statement->statements.empty();
                        });
                    if (enclosing_if != pending.rend()) {
                        const auto* owner = *enclosing_if;
                        // Close intervening blocks and leave 'else' for the owning if.
                        while (pending.back() != owner) {
                            if (pending.back()->kind == StmtKind::Block) {
                                report_missing("expected '}' before 'else'");
                            }
                            complete();
                        }
                        continue;
                    }
                }
            } else if (!parent->statements.empty() &&
                       (parent->kind != StmtKind::If || parent->statements.size() == 2 ||
                        !match(TokenKind::KwElse))) {
                complete();
                continue;
            } else if (at(TokenKind::End) || begins_function()) {
                report_missing("expected a statement body");
                pending.pop_back();
                continue;
            }

            const auto start = position_;
            try {
                auto* child = statement_head();
                if (child->kind == StmtKind::Block || child->kind == StmtKind::If ||
                    child->kind == StmtKind::For) {
                    pending.push_back(child);
                } else {
                    parent->statements.push_back(child);
                }
            } catch (ParseError& error) {
                // Drop a control statement with an invalid unbraced body, then
                // resume at the nearest block that can accept another statement.
                while (pending.back()->kind != StmtKind::Block) {
                    pending.pop_back();
                }
                recover(std::move(error), start, true);
            }
        }
        return root;
    }

    Stmt* if_head(const Token& keyword) {
        auto* result = make_stmt(StmtKind::If, keyword.location);
        expect(TokenKind::LeftParen, "expected '(' after 'if'");
        result->expressions.push_back(expression());
        expect(TokenKind::RightParen, "expected ')' after condition");
        return result;
    }

    Stmt* for_head(const Token& keyword) {
        auto* result = make_stmt(StmtKind::For, keyword.location);
        expect(TokenKind::LeftParen, "expected '(' after 'for'");
        for (int clause = 0; clause < 2; ++clause) {
            result->expressions.push_back(at(TokenKind::Semicolon) ? nullptr : expression());
            expect(TokenKind::Semicolon, "expected ';' after for clause");
        }
        result->expressions.push_back(at(TokenKind::RightParen) ? nullptr : expression());
        expect(TokenKind::RightParen, "expected ')' after for clauses");
        return result;
    }

    // Blocks and control statements are returned before parsing their bodies.
    Stmt* statement_head() {
        const auto start = current();
        if (at(TokenKind::LeftBrace)) {
            return open_block();
        }
        if (begins_declaration()) {
            auto* result = make_stmt(StmtKind::Declaration, start.location);
            result->declaration = declaration(false);
            return result;
        }
        if (match(TokenKind::KwIf)) {
            return if_head(start);
        }
        if (match(TokenKind::KwFor)) {
            return for_head(start);
        }
        if (match(TokenKind::KwPrint)) {
            auto* result = make_stmt(StmtKind::Print, start.location);
            append_expression_list(result->expressions);
            finish_statement("expected ';' after print");
            return result;
        }
        if (match(TokenKind::KwReturn)) {
            auto* result = make_stmt(StmtKind::Return, start.location);
            if (begins_expression(current().kind)) {
                result->expressions.push_back(expression());
            } else if (at(TokenKind::Invalid)) {
                fail("expected an expression");
            }
            finish_statement("expected ';' after return");
            return result;
        }
        auto* result = make_stmt(StmtKind::Expression, start.location);
        result->expressions.push_back(expression());
        finish_statement("expected ';' after expression");
        return result;
    }
};

} // namespace

ParseResult parse(const LexResult& input) {
    return Parser(input.tokens).run();
}

} // namespace bminor
