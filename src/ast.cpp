#include "bminor/ast.hpp"

#include <utility>

namespace bminor {

Node::Node(NodeKind kind, Span span, std::string text)
    : kind(kind), span(std::move(span)), text(std::move(text)) {}

std::string_view node_name(NodeKind kind) {
    switch (kind) {
#define NODE_NAME(value) case NodeKind::value: return #value
        NODE_NAME(Program); NODE_NAME(VarDecl); NODE_NAME(FuncDecl);
        NODE_NAME(Param); NODE_NAME(Type); NODE_NAME(BlockStmt);
        NODE_NAME(IfStmt); NODE_NAME(ForStmt); NODE_NAME(ReturnStmt);
        NODE_NAME(PrintStmt); NODE_NAME(ExprStmt); NODE_NAME(EmptyStmt);
        NODE_NAME(ErrorStmt);
        NODE_NAME(AssignExpr); NODE_NAME(BinaryExpr); NODE_NAME(UnaryExpr);
        NODE_NAME(PostfixExpr); NODE_NAME(CallExpr); NODE_NAME(IndexExpr);
        NODE_NAME(GroupExpr); NODE_NAME(InitList); NODE_NAME(Identifier);
        NODE_NAME(IntegerLiteral); NODE_NAME(BooleanLiteral);
        NODE_NAME(StringLiteral); NODE_NAME(CharLiteral);
#undef NODE_NAME
    }
    return "Unknown";
}

void dump_ast(const Node& node, std::ostream& out, std::size_t indent) {
    out << std::string(indent, ' ') << node_name(node.kind);
    if (!node.text.empty()) out << ' ' << bminor::quoted(node.text);
    out << " @" << bminor::quoted(node.span.begin.file) << ':'
        << node.span.begin.line << ':' << node.span.begin.column
        << " type=" << (node.type_annotation ? *node.type_annotation : "null") << '\n';
    for (const auto& child : node.children) dump_ast(*child, out, indent + 2);
}

} // namespace bminor
