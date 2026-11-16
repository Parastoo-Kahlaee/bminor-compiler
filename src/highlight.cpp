#include "bminor/highlight.hpp"

#include <array>
#include <unordered_map>

namespace bminor {

const StyleInfo& style_info(Style style) {
    static const std::array<StyleInfo, 9> palette{{
        {"default", 244, 244, 244},
        {"kw", 86, 156, 214, true},
        {"type", 78, 201, 176},
        {"fn", 220, 220, 170},
        {"num", 233, 155, 86},
        {"str", 165, 201, 138},
        {"op", 212, 212, 212},
        {"comment", 128, 128, 128, false, true},
        {"error", 244, 71, 71, false, false, true}
    }};
    return palette.at(static_cast<std::size_t>(style));
}

namespace {

Style lexical_style(TokenKind kind) {
    if (kind == TokenKind::Invalid) return Style::Error;
    if (kind == TokenKind::LineComment || kind == TokenKind::BlockComment) return Style::Comment;
    if (is_type_name(kind)) return Style::TypeName;
    if (is_keyword(kind)) return Style::Keyword;
    if (kind == TokenKind::Integer || kind == TokenKind::Boolean) return Style::Number;
    if (kind == TokenKind::String || kind == TokenKind::Character) return Style::Text;
    if (is_operator(kind)) return Style::Operator;
    return Style::Default;
}

class RoleVisitor {
public:
    RoleVisitor(const std::vector<Token>& tokens, std::vector<Style>& styles)
        : tokens_(tokens), styles_(styles) {
        for (std::size_t i = 0; i < tokens.size(); ++i) by_offset_[tokens[i].span.begin.offset] = i;
    }

    void visit(const Node& node) {
        if (node.kind == NodeKind::FuncDecl && !node.children.empty()) name(*node.children[0]);
        if (node.kind == NodeKind::CallExpr && !node.children.empty()) name(*node.children[0]);
        for (const auto& child : node.children) visit(*child);
    }

    void error(const Diagnostic& diagnostic) {
        const auto found = by_offset_.find(diagnostic.span.begin.offset);
        if (found == by_offset_.end()) return;
        auto index = found->second;
        if (tokens_[index].kind == TokenKind::End) {
            while (index > 0 && (is_trivia(tokens_[index].kind) || tokens_[index].kind == TokenKind::End))
                --index;
        }
        if (!is_trivia(tokens_[index].kind) && tokens_[index].kind != TokenKind::End)
            styles_[index] = Style::Error;
    }

private:
    const std::vector<Token>& tokens_;
    std::vector<Style>& styles_;
    std::unordered_map<std::size_t, std::size_t> by_offset_;

    void name(const Node& node) {
        if (node.kind == NodeKind::GroupExpr && !node.children.empty()) {
            name(*node.children[0]);
        } else if (node.kind == NodeKind::Identifier) {
            const auto found = by_offset_.find(node.span.begin.offset);
            if (found != by_offset_.end() && tokens_[found->second].kind == TokenKind::Identifier)
                styles_[found->second] = Style::Function;
        }
    }
};

} // namespace

std::vector<Style> classify(const std::vector<Token>& tokens, const Node* root,
                            const std::vector<Diagnostic>& diagnostics) {
    std::vector<Style> styles;
    styles.reserve(tokens.size());
    for (const auto& token : tokens) styles.push_back(lexical_style(token.kind));
    RoleVisitor visitor(tokens, styles);
    if (root) visitor.visit(*root);
    for (const auto& diagnostic : diagnostics) visitor.error(diagnostic);
    return styles;
}

} // namespace bminor
