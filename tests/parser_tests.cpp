#include "parser.hpp"

#include <cassert>
#include <utility>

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

    using bminor::StmtKind;
    const bminor::Source statements{
        "statements.bminor",
        "show: function void(a: array [] integer) = {\n"
        "    local: array [2] array [1] integer = {{1}, {2}};\n"
        "    for (; true;) { print a[0], \"item\"; }\n"
        "    if (true) if (false) print \"yes\"; else print \"no\";\n"
        "    show(a);\n"
        "    return;\n"
        "}\n"
    };
    const auto full = bminor::parse(bminor::lex(statements));
    assert(full.diagnostics.empty() && full.program.declarations.size() == 1);
    const auto& definition = *full.program.declarations[0];
    assert(definition.kind == DeclKind::FunctionDefinition);
    const auto& body = definition.body->statements;
    assert(body.size() == 5);
    assert(body[0]->kind == StmtKind::Declaration);
    const auto& data = *body[0]->declaration->initializer;
    assert(data.kind == ExprKind::Initializer && data.children.size() == 2);
    assert(data.children[1]->children[0]->token.lexeme == "2");
    assert(body[1]->kind == StmtKind::For && body[1]->expressions.size() == 3);
    assert(body[1]->expressions[0] == nullptr && body[1]->expressions[2] == nullptr);
    const auto& print = *body[1]->statements[0]->statements[0];
    assert(print.kind == StmtKind::Print && print.expressions.size() == 2);
    assert(body[2]->kind == StmtKind::If && body[2]->statements.size() == 1);
    assert(body[2]->statements[0]->kind == StmtKind::If &&
           body[2]->statements[0]->statements.size() == 2);
    assert(body[3]->kind == StmtKind::Expression &&
           body[3]->expressions[0]->kind == ExprKind::Call);
    assert(body[4]->kind == StmtKind::Return && body[4]->expressions.empty());

    const bminor::Source broken{
        "broken.bminor",
        "wrong: integer = ;\n"
        "next: integer\n"
        "saved: integer = 2;\n"
        "process: function void() = {\n"
        "    local: array [1] integer = {1,};\n"
        "    print @;\n"
        "    print ;\n"
        "    if (true) { print ; return; }\n"
        "    return;\n"
        "}\n"
        "last: integer;\n"
    };
    const auto broken_lex = bminor::lex(broken);
    const auto recovered = bminor::parse(broken_lex);
    assert(broken_lex.diagnostics.size() == 1);
    assert(recovered.diagnostics.size() == 5);
    assert(recovered.diagnostics[0].location.line == 1);
    assert(recovered.diagnostics[1].location.line == 3);
    assert(recovered.diagnostics[2].location.line == 5);
    assert(recovered.diagnostics[3].location.line == 7);
    assert(recovered.diagnostics[4].location.line == 8);
    assert(recovered.program.declarations.size() == 3);
    assert(recovered.program.declarations[0]->name.lexeme == "saved");
    const auto& recoveredBody = recovered.program.declarations[1]->body->statements;
    assert(recoveredBody.size() == 2 && recoveredBody[1]->kind == StmtKind::Return);
    assert(recoveredBody[0]->statements[0]->statements[0]->kind == StmtKind::Return);
    assert(recovered.program.declarations[2]->name.lexeme == "last");

    const bminor::Source unterminated{"open.bminor", "f: function void() = { return;"};
    const auto open = bminor::parse(bminor::lex(unterminated));
    assert(open.diagnostics.size() == 1);
    assert(open.program.declarations[0]->body->statements.size() == 1);

    const bminor::Source deep{
        "deep.bminor", "n: integer = " + std::string(600, '!') + "true; keep: integer;"
    };
    const auto limited = bminor::parse(bminor::lex(deep));
    assert(limited.diagnostics.size() == 1);
    assert(limited.diagnostics[0].message == "syntax nesting is too deep");
    assert(limited.program.declarations[0]->name.lexeme == "keep");

    std::string chain = "long_value: integer = ";
    for (int term = 0; term < 30000; ++term) {
        chain += "1+";
    }
    chain += "1; @; keep: integer;";
    const bminor::Source long_line{"long.bminor", std::move(chain)};
    const auto long_lexed = bminor::lex(long_line);
    const auto long_parsed = bminor::parse(long_lexed);
    assert(long_lexed.diagnostics.size() == 1 && long_parsed.diagnostics.empty());
    assert(long_parsed.program.declarations.size() == 2);
    assert(long_parsed.program.declarations[1]->name.lexeme == "keep");
}
