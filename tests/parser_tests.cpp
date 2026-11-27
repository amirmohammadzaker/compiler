#include "parser.hpp"

#include <cassert>

int main() {
    using bminor::DeclKind;
    using bminor::TokenKind;

    const bminor::Source source{
        "declarations.bminor",
        "// declarations\n"
        "count: integer;\n"
        "matrix: array [2] array [3] char;\n"
        "show: function void(input: array [] char, count: integer);\n"
    };
    const auto result = bminor::parse(bminor::lex(source));
    assert(result.diagnostics.empty());
    assert(result.program.declarations.size() == 3);

    const auto& count = *result.program.declarations[0];
    assert(count.kind == DeclKind::Variable && count.name.lexeme == "count");
    assert(count.location.file == source.file && count.location.line == 2);
    assert(count.inferred_type == nullptr && count.type->kind == TokenKind::KwInteger);

    const auto& matrix = *result.program.declarations[1];
    assert(matrix.type->kind == TokenKind::KwArray && matrix.type->size->token.lexeme == "2");
    assert(matrix.type->element->size->token.lexeme == "3");
    assert(matrix.type->element->element->kind == TokenKind::KwChar);

    const auto& show = *result.program.declarations[2];
    assert(show.kind == DeclKind::FunctionPrototype && show.type->kind == TokenKind::KwVoid);
    assert(show.parameters.size() == 2);
    assert(show.parameters[0].type->kind == TokenKind::KwArray);
    assert(show.parameters[0].type->size == nullptr);
    assert(show.parameters[1].name.lexeme == "count");

    using bminor::ExprKind;
    const bminor::Source expressions{
        "expressions.bminor",
        "numeric: integer = 2 + 3 * 4 ^ 5 ^ 6;\n"
        "condition: boolean = a < b == c && d || e;\n"
        "assignment: integer = x = y = -f(7, a[1]++);\n"
        "grouped: integer = (8 - 3) - 2;\n"
    };
    const auto parsed = bminor::parse(bminor::lex(expressions));
    assert(parsed.diagnostics.empty() && parsed.program.declarations.size() == 4);

    const auto& sum = *parsed.program.declarations[0]->initializer;
    assert(sum.token.kind == TokenKind::Plus);
    const auto& product = *sum.children[1];
    assert(product.token.kind == TokenKind::Star);
    assert(product.children[1]->token.kind == TokenKind::Caret &&
           product.children[1]->children[1]->token.kind == TokenKind::Caret);

    const auto& condition = *parsed.program.declarations[1]->initializer;
    assert(condition.token.kind == TokenKind::Or);
    assert(condition.children[0]->token.kind == TokenKind::And &&
           condition.children[0]->children[0]->token.kind == TokenKind::Equal);
    assert(condition.children[0]->children[0]->children[0]->token.kind == TokenKind::Less);

    const auto& assignment = *parsed.program.declarations[2]->initializer;
    assert(assignment.token.kind == TokenKind::Assign &&
           assignment.children[1]->token.kind == TokenKind::Assign);
    const auto& negated = *assignment.children[1]->children[1];
    assert(negated.kind == ExprKind::Prefix);
    const auto& call = *negated.children[0];
    assert(call.kind == ExprKind::Call && call.children.size() == 3);
    assert(call.children[0]->token.lexeme == "f" && call.location.column == 32);
    assert(call.children[2]->kind == ExprKind::Postfix &&
           call.children[2]->children[0]->kind == ExprKind::Index);

    const auto& grouped = *parsed.program.declarations[3]->initializer;
    assert(grouped.children[0]->kind == ExprKind::Parenthesized);
    assert(grouped.children[0]->children[0]->token.kind == TokenKind::Minus);

    const bminor::Source subtraction{"left.bminor", "x: integer = 8-3-2;"};
    const auto left = bminor::parse(bminor::lex(subtraction));
    assert(left.diagnostics.empty());
    assert(left.program.declarations[0]->initializer->children[0]->kind == ExprKind::Binary);
}
