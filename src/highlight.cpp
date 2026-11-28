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
            if (error.points_to_token) {
                errors_.insert(error.location.offset);
            }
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
        for (; type; type = type->element) {
            visit(type->size);
        }
    }

    void visit(const Decl& declaration) {
        if (declaration.kind != DeclKind::Variable) {
            functions_.insert(declaration.name.location.offset);
        }
        visit(declaration.type);
        for (const auto& parameter : declaration.parameters) {
            visit(parameter.type);
        }
        visit(declaration.initializer);
        if (declaration.body) {
            visit(*declaration.body);
        }
    }

    void visit(const Stmt& statement) {
        std::vector<const Stmt*> pending{&statement};
        while (!pending.empty()) {
            const auto* node = pending.back();
            pending.pop_back();
            if (node->declaration) {
                visit(*node->declaration);
            }
            for (const auto* expression : node->expressions) {
                visit(expression);
            }
            pending.insert(pending.end(), node->statements.begin(), node->statements.end());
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

std::string_view html_class(Style style) {
    switch (style) {
    case Style::Keyword:  return "kw";
    case Style::Type:     return "type";
    case Style::Variable: return "name";
    case Style::Function: return "function";
    case Style::Number:   return "lit";
    case Style::Text:     return "text";
    case Style::Operator: return "op";
    case Style::Comment:  return "comment";
    case Style::Error:    return "error";
    case Style::Plain:    return {};
    }
    return {};
}

void write_escaped(std::ostream& output, std::string_view text) {
    for (const char character : text) {
        switch (character) {
        case '&': output << "&amp;"; break;
        case '<': output << "&lt;"; break;
        case '>': output << "&gt;"; break;
        case '"': output << "&quot;"; break;
        case '\'': output << "&#39;"; break;
        default: output.put(character); break;
        }
    }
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

void render_html(std::ostream& output, const LexResult& lexed, const ParseResult& parsed) {
    const Roles roles(parsed);
    output << R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>B-Minor source</title>
<style>
body { color: #e6edf3; background: #151b23; margin: 1.5rem; }
pre { overflow: auto; tab-size: 4; font: 1rem/1.5 monospace; }
.kw { color: #8ab9ff; font-weight: bold; }
.type { color: #7bded1; }
.function { color: #ffdb7a; }
.lit { color: #ffb578; }
.text { color: #a9d993; }
.op { color: #d6dce5; }
.comment { color: #9aa7ba; font-style: italic; }
.error { color: #ffa4a4; text-decoration: underline; }
</style>
</head>
<body>
<pre>
)HTML";
    // HTML parsers discard the first line feed immediately after a pre tag.
    for (const auto& token : lexed.tokens) {
        if (token.kind == TokenKind::End) {
            break;
        }
        const auto css_class = html_class(classify(token, roles));
        if (!css_class.empty()) {
            output << "<span class=\"" << css_class << "\">";
        }
        write_escaped(output, token.lexeme);
        if (!css_class.empty()) {
            output << "</span>";
        }
    }
    output << "</pre>\n</body>\n</html>\n";
}

} // namespace bminor
