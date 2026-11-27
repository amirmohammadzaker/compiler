#include "highlight.hpp"

#include <ostream>
#include <unordered_set>

namespace bminor {
namespace {

enum class Style {
    Plain, Keyword, Type, Variable, Function, Number, Text, Operator, Comment, Error
};

class Roles {
public:
    explicit Roles(const ParseResult& parsed) {
        for (const auto& error : parsed.diagnostics) {
            errors_.insert(error.location.offset);
        }
        for (const auto& declaration : parsed.program.declarations) {
            visit(*declaration);
        }
    }

    bool is_function(const Token& token) const {
        return functions_.count(token.location.offset) != 0;
    }

    bool is_error(const Token& token) const {
        return errors_.count(token.location.offset) != 0;
    }

private:
    std::unordered_set<std::size_t> functions_;
    std::unordered_set<std::size_t> errors_;

    void visit(const Expr* expression) {
        if (!expression) {
            return;
        }
        std::vector<const Expr*> pending{expression};
        while (!pending.empty()) {
            const auto* node = pending.back();
            pending.pop_back();

            if (node->kind == ExprKind::Call) {
                const auto* callee = node->children.front();
                while (callee->kind == ExprKind::Parenthesized) {
                    callee = callee->children.front();
                }
                if (callee->kind == ExprKind::Name) {
                    functions_.insert(callee->token.location.offset);
                }
            }
            for (const auto& child : node->children) {
                pending.push_back(child);
            }
        }
    }

    void visit(const Type* type) {
        for (; type; type = type->element.get()) {
            visit(type->size);
        }
    }

    void visit(const Decl& declaration) {
        if (declaration.kind != DeclKind::Variable) {
            functions_.insert(declaration.name.location.offset);
        }
        visit(declaration.type.get());
        for (const auto& parameter : declaration.parameters) {
            visit(parameter.type.get());
        }
        visit(declaration.initializer);
        if (declaration.body) {
            visit(*declaration.body);
        }
    }

    void visit(const Stmt& statement) {
        if (statement.declaration) {
            visit(*statement.declaration);
        }
        for (const auto& expression : statement.expressions) {
            visit(expression);
        }
        for (const auto& nested : statement.statements) {
            visit(*nested);
        }
    }
};

Style classify(const Token& token, const Roles& roles) {
    if (token.kind == TokenKind::Invalid || roles.is_error(token)) {
        return Style::Error;
    }
    switch (token.kind) {
    case TokenKind::Identifier:
        return roles.is_function(token) ? Style::Function : Style::Variable;
    case TokenKind::KwBoolean:
    case TokenKind::KwChar:
    case TokenKind::KwInteger:
    case TokenKind::KwString:
    case TokenKind::KwVoid:
        return Style::Type;
    case TokenKind::KwArray:
    case TokenKind::KwElse:
    case TokenKind::KwFor:
    case TokenKind::KwFunction:
    case TokenKind::KwIf:
    case TokenKind::KwPrint:
    case TokenKind::KwReturn:
    case TokenKind::KwWhile:
        return Style::Keyword;
    case TokenKind::IntegerLiteral:
    case TokenKind::BooleanLiteral:
        return Style::Number;
    case TokenKind::CharacterLiteral:
    case TokenKind::StringLiteral:
        return Style::Text;
    case TokenKind::LineComment:
    case TokenKind::BlockComment:
        return Style::Comment;
    case TokenKind::Plus:
    case TokenKind::Minus:
    case TokenKind::Star:
    case TokenKind::Slash:
    case TokenKind::Percent:
    case TokenKind::Caret:
    case TokenKind::Increment:
    case TokenKind::Decrement:
    case TokenKind::Bang:
    case TokenKind::Less:
    case TokenKind::LessEqual:
    case TokenKind::Greater:
    case TokenKind::GreaterEqual:
    case TokenKind::Equal:
    case TokenKind::NotEqual:
    case TokenKind::And:
    case TokenKind::Or:
    case TokenKind::Assign:
        return Style::Operator;
    default:
        return Style::Plain;
    }
}

std::string_view ansi_style(Style style) {
    switch (style) {
    case Style::Keyword:  return "\x1b[1;34m";
    case Style::Type:     return "\x1b[36m";
    case Style::Function: return "\x1b[33m";
    case Style::Number:   return "\x1b[38;5;208m";
    case Style::Text:     return "\x1b[32m";
    case Style::Operator: return "\x1b[37m";
    case Style::Comment:  return "\x1b[2;3;90m";
    case Style::Error:    return "\x1b[4;31m";
    case Style::Plain:
    case Style::Variable: return {};
    }
    return {};
}

} // namespace

void render_ansi(std::ostream& output, const LexResult& lexed, const ParseResult& parsed) {
    const Roles roles(parsed);
    for (const auto& token : lexed.tokens) {
        if (token.kind == TokenKind::End) {
            break;
        }
        const auto style = ansi_style(classify(token, roles));
        if (style.empty()) {
            output << token.lexeme;
        } else {
            output << style << token.lexeme << "\x1b[0m";
        }
    }
}

} // namespace bminor
