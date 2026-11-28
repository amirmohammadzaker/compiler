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

    const bminor::Source missing_delimiters{
        "delimiters.bminor",
        "first: function void() = {\n"
        "    print 1\n"
        "    second();\n"
        "    if (true) print 2\n"
        "    else print 3;\n"
        "second: function void() = { return; }\n"
    };
    const auto repaired = bminor::parse(bminor::lex(missing_delimiters));
    assert(repaired.diagnostics.size() == 3);
    assert(repaired.diagnostics[0].location.line == 3 && !repaired.diagnostics[0].points_to_token);
    assert(repaired.diagnostics[1].location.line == 5 && !repaired.diagnostics[1].points_to_token);
    assert(repaired.diagnostics[2].location.line == 6 && !repaired.diagnostics[2].points_to_token);
    assert(repaired.program.declarations.size() == 2);
    const auto& first_body = repaired.program.declarations[0]->body->statements;
    assert(first_body.size() == 3 && first_body[0]->kind == StmtKind::Print);
    assert(first_body[1]->expressions[0]->kind == ExprKind::Call);
    assert(first_body[2]->statements.size() == 2);
    assert(repaired.program.declarations[1]->name.lexeme == "second" &&
           repaired.program.declarations[1]->kind == DeclKind::FunctionDefinition);

    const bminor::Source missing_if_body{
        "missing-body.bminor", "first: function void() = { if (true)\n"
        "second: function void() = { return; }\n"
    };
    const auto next_function = bminor::parse(bminor::lex(missing_if_body));
    assert(next_function.diagnostics.size() == 2 && next_function.program.declarations.size() == 2);
    assert(next_function.program.declarations[1]->name.lexeme == "second");

    const bminor::Source brace_before_else{
        "brace-before-else.bminor",
        "first: function void() = {\n"
        "    if (true) {\n"
        "        print 1;\n"
        "    else { second(); }\n"
        "    return;\n"
        "}\n"
        "second: function void() = { return; }\n"
    };
    const auto preserved_else = bminor::parse(bminor::lex(brace_before_else));
    assert(preserved_else.diagnostics.size() == 1);
    const auto& brace = preserved_else.diagnostics[0];
    assert(brace.message == "expected '}' before 'else'" && brace.location.line == 4 &&
           brace.location.column == 5 && !brace.points_to_token);
    assert(preserved_else.program.declarations.size() == 2);
    const auto& after_if = preserved_else.program.declarations[0]->body->statements;
    assert(after_if.size() == 2 && after_if[1]->kind == StmtKind::Return);
    assert(after_if[0]->kind == StmtKind::If && after_if[0]->statements.size() == 2);
    const auto* else_body = after_if[0]->statements[1];
    assert(else_body->kind == StmtKind::Block && else_body->statements.size() == 1);
    assert(else_body->statements[0]->expressions[0]->kind == ExprKind::Call);

    const bminor::Source nested_else{
        "nested-else.bminor",
        "f: function void() = { if (true) { if (false) { { print 1;\n"
        "else { print 2; }\n"
        "} else { print 3; } }\n"
    };
    const auto preserved_nested = bminor::parse(bminor::lex(nested_else));
    assert(preserved_nested.diagnostics.size() == 2);
    const auto* outer = preserved_nested.program.declarations[0]->body->statements[0];
    const auto* inner = outer->statements[0]->statements[0];
    assert(outer->kind == StmtKind::If && outer->statements.size() == 2);
    assert(inner->kind == StmtKind::If && inner->statements.size() == 2);
    assert(inner->statements[1]->statements[0]->expressions[0]->token.lexeme == "2");
    assert(outer->statements[1]->statements[0]->expressions[0]->token.lexeme == "3");

    const bminor::Source malformed_then{
        "malformed-then.bminor",
        "f: function void() = { if (true) { print @\nelse { return; } }"
    };
    const auto bad_then_lexed = bminor::lex(malformed_then);
    const auto bad_then = bminor::parse(bad_then_lexed);
    assert(bad_then_lexed.diagnostics.size() == 1 && bad_then.diagnostics.size() == 1);
    assert(bad_then.program.declarations[0]->body->statements[0]->statements.size() == 2);

    const bminor::Source stray_else{
        "stray-else.bminor", "f: function void() = { else return; }"
    };
    const auto rejected_else = bminor::parse(bminor::lex(stray_else));
    assert(rejected_else.diagnostics.size() == 1 && rejected_else.diagnostics[0].points_to_token);
    assert(rejected_else.program.declarations[0]->body->statements[0]->kind == StmtKind::Return);

    constexpr std::size_t depth = 4096;
    std::string deep_source = "grouped: integer = " + std::string(depth, '(') +
                              "1" + std::string(depth, ')') + ";\n";
    deep_source += "prefixed: boolean = " + std::string(depth, '!') + "true;\n";
    deep_source += "nested: integer = ";
    for (std::size_t index = 0; index < depth; ++index) {
        deep_source += "value = 1 + f(items[";
    }
    deep_source += "0";
    for (std::size_t index = 0; index < depth; ++index) {
        deep_source += "])";
    }
    deep_source += ";\narray_value: ";
    for (std::size_t index = 0; index < depth; ++index) {
        deep_source += "array [1] ";
    }
    deep_source += "integer = " + std::string(depth, '{') + "1" + std::string(depth, '}') + ";\n";
    deep_source += "body: function void() = {" + std::string(depth, '{');
    for (std::size_t index = 0; index < depth; ++index) {
        deep_source += "if (true) ";
    }
    deep_source += "return;" + std::string(depth + 1, '}');

    const bminor::Source deep{"deep.bminor", std::move(deep_source)};
    const auto deep_parsed = bminor::parse(bminor::lex(deep));
    assert(deep_parsed.diagnostics.empty() && deep_parsed.program.declarations.size() == 5);
    const auto* grouped_expr = deep_parsed.program.declarations[0]->initializer;
    const auto* prefix_expr = deep_parsed.program.declarations[1]->initializer;
    const auto* array_type = deep_parsed.program.declarations[3]->type;
    const auto* array_init = deep_parsed.program.declarations[3]->initializer;
    const auto* body_node = deep_parsed.program.declarations[4]->body;
    for (std::size_t index = 0; index < depth; ++index) {
        assert(grouped_expr->kind == ExprKind::Parenthesized && prefix_expr->kind == ExprKind::Prefix);
        assert(array_type->kind == TokenKind::KwArray && array_init->kind == ExprKind::Initializer);
        assert(body_node->kind == StmtKind::Block);
        grouped_expr = grouped_expr->children[0];
        prefix_expr = prefix_expr->children[0];
        array_type = array_type->element;
        array_init = array_init->children[0];
        body_node = body_node->statements[0];
    }
    assert(grouped_expr->kind == ExprKind::Literal && prefix_expr->kind == ExprKind::Literal);
    assert(array_type->kind == TokenKind::KwInteger && array_init->kind == ExprKind::Literal);
    assert(body_node->kind == StmtKind::Block);
    body_node = body_node->statements[0];
    for (std::size_t index = 0; index < depth; ++index) {
        assert(body_node->kind == StmtKind::If);
        body_node = body_node->statements[0];
    }
    assert(body_node->kind == StmtKind::Return);

    const bminor::Source malformed_depth{
        "malformed-depth.bminor", "bad: integer = " + std::string(depth, '(') + "1; keep: integer;"
    };
    const auto continued = bminor::parse(bminor::lex(malformed_depth));
    assert(continued.diagnostics.size() == 1 && continued.program.declarations.size() == 1);
    assert(continued.program.declarations[0]->name.lexeme == "keep");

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
