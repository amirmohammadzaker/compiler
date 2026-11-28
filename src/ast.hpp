#ifndef BMINOR_AST_HPP
#define BMINOR_AST_HPP

#include "lexer.hpp"

#include <memory>

namespace bminor {

struct Type;

struct SyntaxNode {
    explicit SyntaxNode(Location start) : location(start) {}

    Location location;
    const Type* inferred_type = nullptr;
};

enum class ExprKind { Literal, Name, Parenthesized, Prefix, Postfix, Binary, Call, Index, Initializer };

struct Expr : SyntaxNode {
    Expr(ExprKind kind, Location start, Token token)
        : SyntaxNode(start), kind(kind), token(token) {}

    ExprKind kind;
    Token token;
    // For calls, the first child is the callee and the remaining children are arguments.
    std::vector<Expr*> children;
};

struct Type : SyntaxNode {
    explicit Type(const Token& keyword) : SyntaxNode(keyword.location), kind(keyword.kind) {}

    TokenKind kind;
    Expr* size = nullptr;
    Type* element = nullptr;
};

struct Parameter : SyntaxNode {
    explicit Parameter(const Token& name) : SyntaxNode(name.location), name(name) {}

    Token name;
    Type* type = nullptr;
};

enum class DeclKind { Variable, FunctionPrototype, FunctionDefinition };
struct Stmt;

struct Decl : SyntaxNode {
    Decl(DeclKind kind, const Token& name) : SyntaxNode(name.location), kind(kind), name(name) {}

    DeclKind kind;
    Token name;
    Type* type = nullptr;
    std::vector<Parameter> parameters;
    Expr* initializer = nullptr;
    Stmt* body = nullptr;
};

enum class StmtKind { Block, Declaration, Expression, If, For, Print, Return };

struct Stmt : SyntaxNode {
    Stmt(StmtKind kind, Location start) : SyntaxNode(start), kind(kind) {}

    StmtKind kind;
    std::unique_ptr<Decl> declaration;
    // For loops preserve all three header slots, including omitted expressions.
    std::vector<Expr*> expressions;
    std::vector<Stmt*> statements;
};

struct Program : SyntaxNode {
    explicit Program(Location start) : SyntaxNode(start) {}

    // Nodes have stable addresses and are destroyed without walking recursive links.
    std::vector<std::unique_ptr<Expr>> expression_storage;
    std::vector<std::unique_ptr<Type>> type_storage;
    std::vector<std::unique_ptr<Stmt>> statement_storage;
    std::vector<std::unique_ptr<Decl>> declarations;
};

} // namespace bminor

#endif
