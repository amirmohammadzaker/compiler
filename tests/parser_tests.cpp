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
}
