#pragma once

#include "bminor/source.hpp"

#include <memory>
#include <optional>
#include <ostream>
#include <vector>

namespace bminor {

enum class NodeKind {
    Program, VarDecl, FuncDecl, Param, Type,
    BlockStmt, IfStmt, ForStmt, ReturnStmt, PrintStmt, ExprStmt, EmptyStmt, ErrorStmt,
    AssignExpr, BinaryExpr, UnaryExpr, PostfixExpr, CallExpr, IndexExpr, GroupExpr,
    InitList, Identifier, IntegerLiteral, BooleanLiteral, StringLiteral, CharLiteral
};

struct Node {
    NodeKind kind;
    Span span;
    std::string text;
    std::optional<std::string> type_annotation;
    std::size_t height = 1;
    // An EOF-recovered block has no closing brace; its scope includes EOF.
    bool open_ended = false;
    std::vector<std::unique_ptr<Node>> children;

    Node(NodeKind kind, Span span, std::string text = {});
};

using NodePtr = std::unique_ptr<Node>;

std::string_view node_name(NodeKind kind);
void dump_ast(const Node& node, std::ostream& out, std::size_t indent = 0);

} // namespace bminor
