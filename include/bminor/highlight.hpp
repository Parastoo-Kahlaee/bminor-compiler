#pragma once

#include "bminor/ast.hpp"
#include "bminor/token.hpp"

namespace bminor {

enum class Style { Default, Keyword, TypeName, Function, Number, Text, Operator, Comment, Error };

struct StyleInfo {
    std::string_view css_class;
    unsigned red, green, blue;
    bool bold = false;
    bool italic = false;
    bool underline = false;
};

const StyleInfo& style_info(Style style);
std::vector<Style> classify(const std::vector<Token>& tokens, const Node* root,
                            const std::vector<Diagnostic>& diagnostics);

} // namespace bminor
