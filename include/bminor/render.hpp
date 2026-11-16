#pragma once

#include "bminor/highlight.hpp"

#include <ostream>

namespace bminor {

void render_ansi(const std::vector<Token>& tokens, const std::vector<Style>& styles,
                 std::ostream& out);
void render_html(const SourceFile& source, const std::vector<Token>& tokens,
                 const std::vector<Style>& styles, std::ostream& out);

} // namespace bminor
